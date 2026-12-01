/* Zephyr behind the board seam - see BddTargetBoard.h.
 *
 * The console is the UART devicetree chooses as zephyr,console, polled, so the
 * same code serves whichever board the build names. A fatal error Zephyr
 * raises is reported through BddTargetBoard_Fault. The run ends through
 * semihosting, which the emulator turns into its own exit status. */
#include "BddTargetBoard.h"
#include "BddTargetOsPrimitives.h"

#include <zephyr/arch/common/semihost.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/fatal.h>
#include <zephyr/kernel.h>

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum
{
    CONSOLE_POLL_MILLISECONDS = 1,
    FAULT_EXIT_STATUS = 3,
    /* SYS_EXIT_EXTENDED and ADP_Stopped_ApplicationExit, from the ARM
     * semihosting specification. Zephyr's own list of operations has no exit. */
    SEMIHOSTING_EXIT_EXTENDED = 0x20,
    SEMIHOSTING_APPLICATION_EXIT = 0x20026
};

static const struct device* const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

static const char* const FATAL_REASONS[] = {
    "CPU exception",
    "spurious interrupt",
    "stack check failed",
    "kernel oops",
    "kernel panic",
};

static inline const char* FatalReasonName(unsigned int reason);

void BddTargetBoard_Init(void)
{
}

void BddTargetBoard_ConsoleWrite(const char* text, size_t length)
{
    for (size_t index = 0U; index < length; index++)
    {
        uart_poll_out(console, (unsigned char) text[index]);
    }
}

char BddTargetBoard_ConsoleRead(void)
{
    unsigned char received = 0U;
    while (uart_poll_in(console, &received) != 0)
    {
        BddTargetOsPrimitives_Sleep(CONSOLE_POLL_MILLISECONDS);
    }
    return (char) received;
}

void BddTargetBoard_Exit(int status)
{
    /* The one semihosting exit that carries a status: the second argument
     * points to a { reason, subcode } block. */
    uint32_t arguments[2] = {SEMIHOSTING_APPLICATION_EXIT, (uint32_t) status};
    (void) semihost_exec((enum semihost_instr) SEMIHOSTING_EXIT_EXTENDED, arguments);
    for (;;)
    {
    }
}

void BddTargetBoard_Fault(const char* what, const char* where)
{
    static const char START[] = "\r\n[board] fault: ";
    BddTargetBoard_ConsoleWrite(START, strlen(START));
    BddTargetBoard_ConsoleWrite(what, strlen(what));
    BddTargetBoard_ConsoleWrite(" ", 1U);
    BddTargetBoard_ConsoleWrite(where, strlen(where));
    BddTargetBoard_ConsoleWrite("\r\n", 2U);
    BddTargetBoard_Exit(FAULT_EXIT_STATUS);
}

/* Replaces Zephyr's own handler, which is a weak symbol, so that a fatal error
 * ends the run as any other fault does. */
void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf* esf)
{
    (void) esf;
    BddTargetBoard_Fault("Zephyr fatal error:", FatalReasonName(reason));
}

static inline const char* FatalReasonName(unsigned int reason)
{
    const char* name = "unknown reason";
    if (reason < (sizeof(FATAL_REASONS) / sizeof(FATAL_REASONS[0])))
    {
        name = FATAL_REASONS[reason];
    }
    return name;
}
