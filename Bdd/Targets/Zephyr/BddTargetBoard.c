/* Zephyr behind the board seam - see BddTargetBoard.h.
 *
 * The console is the UART devicetree chooses as zephyr,console, so the same
 * code serves whichever board the build names. It is written by polling and
 * received under interrupt, because a line sent whole arrives faster than a
 * thread can poll for it. A fatal error Zephyr raises is reported through
 * BddTargetBoard_Fault, unless the isolated caller raised it. How a run ends
 * is the board's, in BddTargetBoardRun_*.c. */
#include "BddTargetBoard.h"

#include "BddTargetIsolatedCaller.h"

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/fatal.h>
#include <zephyr/kernel.h>

#include <stddef.h>
#include <string.h>

enum
{
    RECEIVED_CAPACITY = 4096,
    FAULT_EXIT_STATUS = 3
};

/* What the interrupt has received and the interactive thread has not yet
 * read. A byte that arrives with it full is dropped, so it holds the most the
 * harness writes without waiting for a prompt, which is one scenario's settings
 * and its message: an emulator can deliver all of that before the thread runs. */
K_MSGQ_DEFINE(received, sizeof(unsigned char), RECEIVED_CAPACITY, 1);

static const struct device* const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

static const char* const FATAL_REASONS[] = {
    "CPU exception",
    "spurious interrupt",
    "stack check failed",
    "kernel oops",
    "kernel panic",
};

static void Receive(const struct device* uart, void* context);
static inline const char* FatalReasonName(unsigned int reason);

void BddTargetBoard_Init(void)
{
    (void) uart_irq_callback_user_data_set(console, Receive, NULL);
    uart_irq_rx_enable(console);
}

static void Receive(const struct device* uart, void* context)
{
    (void) context;
    uart_irq_update(uart);
    while (uart_irq_rx_ready(uart) > 0)
    {
        unsigned char byte = 0U;
        if (uart_fifo_read(uart, &byte, 1) == 1)
        {
            (void) k_msgq_put(&received, &byte, K_NO_WAIT);
        }
    }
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
    unsigned char byte = 0U;
    (void) k_msgq_get(&received, &byte, K_FOREVER);
    return (char) byte;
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
 * ends the run as any other fault does. A fault of the isolated caller is the
 * exception: the handler returns, and Zephyr ends that thread alone. */
void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf* esf)
{
    (void) esf;
    const char* name = FatalReasonName(reason);
    if (!BddTargetIsolatedCaller_IsAtFault(name))
    {
        BddTargetBoard_Fault("Zephyr fatal error:", name);
    }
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
