/* Board support for the NUCLEO-F767ZI over ST's HAL.
 *
 * Cross build only, so not host-tested: the target checklist in README.md
 * covers it on the board. */

#include "Board.h"

#include "stm32f7xx_hal.h"

enum
{
    /* The user LEDs, all on port B. */
    LED_GREEN_PIN = GPIO_PIN_0,
    LED_BLUE_PIN = GPIO_PIN_7,
    LED_RED_PIN = GPIO_PIN_14,

    /* USART3, which the ST-LINK carries as its virtual COM port. Port D. */
    CONSOLE_TX_PIN = GPIO_PIN_8,
    CONSOLE_RX_PIN = GPIO_PIN_9,
    CONSOLE_BAUD_RATE = 115200,

    /* HAL_UART_Transmit takes its length as 16 bits. */
    CONSOLE_WRITE_CHUNK = 0xFFFF,

    /* Received bytes wait here between the interrupt and the reader. A power
     * of two, so an index wraps with a mask; one slot always stays empty. */
    CONSOLE_RING_SIZE = 512,
    CONSOLE_RING_MASK = CONSOLE_RING_SIZE - 1,

    /* Above the millisecond tick, which the HAL leaves at the lowest
     * priority, 15. The handler makes no kernel call, so the kernel's
     * interrupt ceiling does not constrain it. */
    CONSOLE_INTERRUPT_PRIORITY = 6,

    /* The millisecond count is TIM6, which nothing else on the board uses,
     * counting microseconds up to one millisecond. SysTick is left for a
     * kernel. */
    TICK_TIMER_HZ = 1000000,
    TICK_TIMER_PERIOD = 1000,

    /* A character leaves in under 100 microseconds, a few thousand turns of
     * the loop that waits for it. */
    FAULT_WAIT_LOOPS = 1000000,

    /* Indices of LR and PC in the frame the core stacks, and its length. */
    STACKED_LR = 5,
    STACKED_PC = 6,
    STACKED_WORDS = 8,

    /* The part's RAM, from the DTCM to the end of SRAM2. */
    RAM_START = 0x20000000,
    RAM_END = 0x20080000,
    HEX_DIGITS = 8,
    BITS_PER_HEX_DIGIT = 4,

    /* The exceptions that report through Board_ReportFault, as the core
     * numbers them. */
    EXCEPTION_NMI = 2,
    EXCEPTION_HARD_FAULT = 3,
    EXCEPTION_MEMORY_MANAGEMENT = 4,
    EXCEPTION_BUS_FAULT = 5,
    EXCEPTION_USAGE_FAULT = 6,
    EXCEPTION_DEBUG_MONITOR = 12,

    /* The MPU's first region, and the only one used. */
    ETHERNET_DMA_REGION = MPU_REGION_NUMBER0,
    HIGHEST_BIT_OF_A_WORD = 31,

    /* 8 MHz in, divided to 2 MHz, multiplied to a 432 MHz VCO, halved to a
     * 216 MHz system clock. Q gives the 48 MHz the USB, RNG and SDMMC want. */
    PLL_M = 4,
    PLL_N = 216,
    PLL_Q = 9
};

/* Where the linker script puts the memory the Ethernet DMA reads and writes. */
// NOLINTNEXTLINE(readability-identifier-naming,bugprone-reserved-identifier) -- the linker script's name
extern uint8_t _ethernet_dma_start[];
// NOLINTNEXTLINE(readability-identifier-naming,bugprone-reserved-identifier) -- the linker script's name
extern uint8_t _ethernet_dma_end[];

static UART_HandleTypeDef console;

/* Written by the receive interrupt and read by Board_ConsoleTryRead. Only the
 * interrupt moves the head and only the reader moves the tail, and each is
 * one aligned word, so no lock is needed. */
static volatile uint8_t consoleRing[CONSOLE_RING_SIZE];
static volatile uint32_t consoleRingHead;
static volatile uint32_t consoleRingTail;

static inline void Board_KeepEthernetDmaMemoryUncached(void);
static inline void Board_ConfigureLeds(void);
static inline void Board_ConfigureClock(void);
static inline bool Board_StartPll(void);
static inline bool Board_SwitchToPll(void);
static inline uint32_t Board_TickTimerClockHz(void);
static inline void Board_ConfigureConsole(void);
static inline uint16_t Board_LedPin(enum BoardLed led);
static inline void Board_ConsoleRingPut(uint8_t received);
static inline void Board_FaultBegin(const char* what);
static void Board_FaultWrite(const char* text);
static inline void Board_FaultWaitFor(uint32_t flag);
static inline void Board_FaultEnd(void);
static void Board_FaultWriteWord(const char* label, uint32_t value);
static inline void Board_PutHex(char* eightDigits, uint32_t value);
static inline const char* Board_FaultName(uint32_t exception);
static inline bool Board_FrameIsReadable(const uint32_t* stacked);

/* Called only from the fault handlers' assembler. */
void Board_ReportFault(const uint32_t* stacked);
void HardFault_Handler(void);
void NMI_Handler(void);
void MemManage_Handler(void);
void BusFault_Handler(void);
void UsageFault_Handler(void);
void DebugMon_Handler(void);

void Board_Init(void)
{
    /* Before the data cache is on, so the DMA's memory is never cached. */
    Board_KeepEthernetDmaMemoryUncached();
    SCB_EnableICache();
    SCB_EnableDCache();
    HAL_Init();
    Board_ConfigureLeds();
    Board_ConfigureClock();
    Board_ConfigureConsole();
}

/* The Ethernet DMA reads and writes its descriptors and frame buffers without
 * the processor's knowledge, and ST's driver does no cache maintenance on
 * them. So the linker script's ETHDMA region, which holds them, is made
 * non-cacheable. The linker script holds the region's length to a power of
 * two; the MPU takes a length as that power less one. Every other address
 * keeps the default memory map. */
static inline void Board_KeepEthernetDmaMemoryUncached(void)
{
    MPU_Region_InitTypeDef region = {0};
    HAL_MPU_Disable();
    region.Enable = MPU_REGION_ENABLE;
    region.Number = ETHERNET_DMA_REGION;
    region.BaseAddress = (uint32_t) _ethernet_dma_start;
    uint32_t length = (uint32_t) (_ethernet_dma_end - _ethernet_dma_start);
    region.Size = (uint8_t) (HIGHEST_BIT_OF_A_WORD - (uint32_t) __builtin_clz(length) - 1U);
    region.AccessPermission = MPU_REGION_FULL_ACCESS;
    region.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
    /* Normal memory, neither cached nor write-buffered. */
    region.TypeExtField = MPU_TEX_LEVEL1;
    region.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
    region.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    region.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    HAL_MPU_ConfigRegion(&region);
    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

static inline void Board_ConfigureLeds(void)
{
    GPIO_InitTypeDef leds = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE();
    leds.Pin = LED_GREEN_PIN | LED_BLUE_PIN | LED_RED_PIN;
    leds.Mode = GPIO_MODE_OUTPUT_PP;
    leds.Pull = GPIO_NOPULL;
    leds.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &leds);
}

static inline void Board_ConfigureClock(void)
{
    bool started = Board_StartPll();
    if (started)
    {
        started = Board_SwitchToPll();
    }
    if (!started)
    {
        Board_Halt(true);
    }
}

static inline bool Board_StartPll(void)
{
    RCC_OscInitTypeDef oscillator = {0};
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    oscillator.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    oscillator.HSEState = RCC_HSE_BYPASS;
    oscillator.PLL.PLLState = RCC_PLL_ON;
    oscillator.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    oscillator.PLL.PLLM = PLL_M;
    oscillator.PLL.PLLN = PLL_N;
    oscillator.PLL.PLLP = RCC_PLLP_DIV2;
    oscillator.PLL.PLLQ = PLL_Q;
    oscillator.PLL.PLLR = 2;
    /* Above 180 MHz the regulator has to be in over-drive before the switch. */
    return (HAL_RCC_OscConfig(&oscillator) == HAL_OK) && (HAL_PWREx_EnableOverDrive() == HAL_OK);
}

static inline bool Board_SwitchToPll(void)
{
    RCC_ClkInitTypeDef clocks = {0};
    clocks.ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clocks.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clocks.AHBCLKDivider = RCC_SYSCLK_DIV1;
    /* APB1 is limited to 54 MHz. APB2 could run at 108 MHz and is held to 54
     * as well: it clocks SPI4, whose slowest rate is the bus divided by 256,
     * and the SD card on it has to be started at no more than 400 kHz. */
    clocks.APB1CLKDivider = RCC_HCLK_DIV4;
    clocks.APB2CLKDivider = RCC_HCLK_DIV4;
    return HAL_RCC_ClockConfig(&clocks, FLASH_LATENCY_7) == HAL_OK;
}

static inline void Board_ConfigureConsole(void)
{
    GPIO_InitTypeDef pins = {0};
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_USART3_CLK_ENABLE();
    pins.Pin = CONSOLE_TX_PIN | CONSOLE_RX_PIN;
    pins.Mode = GPIO_MODE_AF_PP;
    pins.Pull = GPIO_PULLUP;
    pins.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    pins.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOD, &pins);

    console.Instance = USART3;
    console.Init.BaudRate = CONSOLE_BAUD_RATE;
    console.Init.WordLength = UART_WORDLENGTH_8B;
    console.Init.StopBits = UART_STOPBITS_1;
    console.Init.Parity = UART_PARITY_NONE;
    console.Init.Mode = UART_MODE_TX_RX;
    console.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    console.Init.OverSampling = UART_OVERSAMPLING_16;
    console.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    /* With overrun detection on, a byte arriving before the interrupt had
     * taken the last would stop the receiver until the flag was cleared. With
     * it off, the newer byte replaces the older. */
    console.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_RXOVERRUNDISABLE_INIT;
    console.AdvancedInit.OverrunDisable = UART_ADVFEATURE_OVERRUN_DISABLE;
    if (HAL_UART_Init(&console) != HAL_OK)
    {
        Board_Halt(true);
    }
    __HAL_UART_ENABLE_IT(&console, UART_IT_RXNE);
    HAL_NVIC_SetPriority(USART3_IRQn, CONSOLE_INTERRUPT_PRIORITY, 0);
    HAL_NVIC_EnableIRQ(USART3_IRQn);
}

void Board_ConsoleWrite(const char* text, size_t length)
{
    while (length > 0U)
    {
        size_t chunk = (length > (size_t) CONSOLE_WRITE_CHUNK) ? (size_t) CONSOLE_WRITE_CHUNK : length;
        (void) HAL_UART_Transmit(&console, (const uint8_t*) text, (uint16_t) chunk, HAL_MAX_DELAY);
        text += chunk;
        length -= chunk;
    }
}

bool Board_ConsoleTryRead(char* received)
{
    uint32_t tail = consoleRingTail;
    bool arrived = tail != consoleRingHead;
    if (arrived)
    {
        *received = (char) consoleRing[tail];
        consoleRingTail = (tail + 1U) & (uint32_t) CONSOLE_RING_MASK;
    }
    return arrived;
}

uint32_t Board_Milliseconds(void)
{
    return HAL_GetTick();
}

void Board_Halt(bool withRedLed)
{
    __disable_irq();
    if (withRedLed)
    {
        HAL_GPIO_WritePin(GPIOB, LED_RED_PIN, GPIO_PIN_SET);
    }
    for (;;)
    {
    }
}

void Board_Fault(const char* what, const char* where)
{
    Board_FaultBegin(what);
    Board_FaultWrite(" ");
    Board_FaultWrite(where);
    Board_FaultEnd();
}

static inline void Board_FaultBegin(const char* what)
{
    __disable_irq();
    Board_FaultWrite("\r\n[board] fault: ");
    Board_FaultWrite(what);
}

/* The HAL's transmit is not used: the fault may have interrupted one, and
 * the HAL would refuse a second. */
static void Board_FaultWrite(const char* text)
{
    for (const char* next = text; *next != '\0'; next++)
    {
        Board_FaultWaitFor(USART_ISR_TXE);
        USART3->TDR = (uint8_t) *next;
    }
    Board_FaultWaitFor(USART_ISR_TC);
}

/* Bounded: before the console is opened the transmitter never empties, and
 * the halt and its LED still have to be reached. */
static inline void Board_FaultWaitFor(uint32_t flag)
{
    for (uint32_t i = 0U; ((USART3->ISR & flag) == 0U) && (i < (uint32_t) FAULT_WAIT_LOOPS); i++)
    {
    }
}

static inline void Board_FaultEnd(void)
{
    Board_FaultWrite("\r\n");
    Board_Halt(true);
}

/* Called by a fault's handler with the registers the core stacked as it took
 * the fault. A stack pointer that has left the RAM is reported and not read:
 * reading it here would be a second fault, which stops the core with nothing
 * said. */
void Board_ReportFault(const uint32_t* stacked)
{
    uint32_t pc = 0U;
    uint32_t lr = 0U;
    if (Board_FrameIsReadable(stacked))
    {
        pc = stacked[STACKED_PC];
        lr = stacked[STACKED_LR];
    }
    Board_FaultBegin(Board_FaultName(__get_IPSR()));
    Board_FaultWriteWord(" pc=0x", pc);
    Board_FaultWriteWord(" lr=0x", lr);
    Board_FaultWriteWord(" sp=0x", (uint32_t) (uintptr_t) stacked);
    Board_FaultWriteWord(" cfsr=0x", SCB->CFSR);
    Board_FaultWriteWord(" mmfar=0x", SCB->MMFAR);
    Board_FaultWriteWord(" bfar=0x", SCB->BFAR);
    Board_FaultEnd();
}

static inline bool Board_FrameIsReadable(const uint32_t* stacked)
{
    uintptr_t first = (uintptr_t) stacked;
    uintptr_t length = (uintptr_t) STACKED_WORDS * sizeof(uint32_t);
    return (first >= (uintptr_t) RAM_START) && (first <= ((uintptr_t) RAM_END - length));
}

static inline const char* Board_FaultName(uint32_t exception)
{
    const char* name = "unexpected exception";
    switch (exception)
    {
        case EXCEPTION_NMI:
            name = "non-maskable interrupt";
            break;
        case EXCEPTION_HARD_FAULT:
            name = "hard fault";
            break;
        case EXCEPTION_MEMORY_MANAGEMENT:
            name = "memory management fault";
            break;
        case EXCEPTION_BUS_FAULT:
            name = "bus fault";
            break;
        case EXCEPTION_USAGE_FAULT:
            name = "usage fault";
            break;
        case EXCEPTION_DEBUG_MONITOR:
            name = "debug monitor";
            break;
        default:
            break;
    }
    return name;
}

static void Board_FaultWriteWord(const char* label, uint32_t value)
{
    char digits[HEX_DIGITS + 1] = {0};
    Board_PutHex(digits, value);
    Board_FaultWrite(label);
    Board_FaultWrite(digits);
}

static inline void Board_PutHex(char* eightDigits, uint32_t value)
{
    static const char DIGITS[] = "0123456789abcdef";
    for (uint32_t i = 0U; i < (uint32_t) HEX_DIGITS; i++)
    {
        uint32_t shift = ((uint32_t) HEX_DIGITS - 1U - i) * (uint32_t) BITS_PER_HEX_DIGIT;
        eightDigits[i] = DIGITS[(value >> shift) & 0xFU];
    }
}

/* The core stacks the registers on whichever stack was in use, which bit 2 of
 * the link register names. The handler names are the ones in ST's vector
 * table, which sends any it is not given to a loop that says nothing. The HAL
 * enables the memory management fault as it switches the MPU on, so a jump
 * into address space the core will not execute arrives there and not as a
 * hard fault. */
__attribute__((naked)) void HardFault_Handler(void)
{
    __asm volatile("tst lr, #4\n"
                   "ite eq\n"
                   "mrseq r0, msp\n"
                   "mrsne r0, psp\n"
                   "b Board_ReportFault\n");
}

void NMI_Handler(void) __attribute__((alias("HardFault_Handler")));
void MemManage_Handler(void) __attribute__((alias("HardFault_Handler")));
void BusFault_Handler(void) __attribute__((alias("HardFault_Handler")));
void UsageFault_Handler(void) __attribute__((alias("HardFault_Handler")));
void DebugMon_Handler(void) __attribute__((alias("HardFault_Handler")));

void Board_LedToggle(enum BoardLed led)
{
    HAL_GPIO_TogglePin(GPIOB, Board_LedPin(led));
}

static inline uint16_t Board_LedPin(enum BoardLed led)
{
    uint16_t pin = LED_GREEN_PIN;
    if (led == BOARD_LED_BLUE)
    {
        pin = LED_BLUE_PIN;
    }
    else if (led == BOARD_LED_RED)
    {
        pin = LED_RED_PIN;
    }
    else
    {
        /* Green, already chosen. */
    }
    return pin;
}

/* The HAL calls this from HAL_Init, and again whenever the clock tree
 * changes, to start its millisecond count. ST's own version, which this
 * replaces, takes SysTick. The parameter is named as ST's prototype has it. */
HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority) // NOLINT(readability-identifier-naming) -- ST's name
{
    __HAL_RCC_TIM6_CLK_ENABLE();
    TIM6->CR1 = 0U;
    TIM6->PSC = (Board_TickTimerClockHz() / (uint32_t) TICK_TIMER_HZ) - 1U;
    TIM6->ARR = (uint32_t) TICK_TIMER_PERIOD - 1U;
    /* Load the prescaler now, not at the first overflow, then drop the update
     * that doing so raises. */
    TIM6->EGR = TIM_EGR_UG;
    TIM6->SR = 0U;
    TIM6->DIER = TIM_DIER_UIE;
    HAL_NVIC_SetPriority(TIM6_DAC_IRQn, TickPriority, 0);
    HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);
    TIM6->CR1 = TIM_CR1_CEN;
    uwTickPrio = TickPriority;
    return HAL_OK;
}

/* A timer on APB1 is clocked at the bus frequency, or at twice it when the
 * bus is divided down from the core clock. */
static inline uint32_t Board_TickTimerClockHz(void)
{
    RCC_ClkInitTypeDef clocks = {0};
    uint32_t flashLatency = 0U;
    HAL_RCC_GetClockConfig(&clocks, &flashLatency);
    uint32_t timerClock = HAL_RCC_GetPCLK1Freq();
    if (clocks.APB1CLKDivider != RCC_HCLK_DIV1)
    {
        timerClock *= 2U;
    }
    return timerClock;
}

/* The millisecond tick. */
void TIM6_DAC_IRQHandler(void)
{
    TIM6->SR = 0U;
    HAL_IncTick();
}

/* The console's receive interrupt. Reading the data register clears the
 * request. */
void USART3_IRQHandler(void)
{
    if (__HAL_UART_GET_FLAG(&console, UART_FLAG_RXNE) != 0U)
    {
        Board_ConsoleRingPut((uint8_t) (console.Instance->RDR & 0xFFU));
    }
}

/* A byte that finds the ring full is dropped. */
static inline void Board_ConsoleRingPut(uint8_t received)
{
    uint32_t head = consoleRingHead;
    uint32_t next = (head + 1U) & (uint32_t) CONSOLE_RING_MASK;
    if (next != consoleRingTail)
    {
        consoleRing[head] = received;
        consoleRingHead = next;
    }
}
