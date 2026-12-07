/* A run under an emulator - see BddTargetBoard.h.
 *
 * The run ends through semihosting, which the emulator turns into its own
 * exit status. */
#include "BddTargetBoard.h"

#include <zephyr/arch/common/semihost.h>

#include <stdint.h>

enum
{
    /* SYS_EXIT_EXTENDED and ADP_Stopped_ApplicationExit, from the ARM
     * semihosting specification. Zephyr's own list of operations has no exit. */
    SEMIHOSTING_EXIT_EXTENDED = 0x20,
    SEMIHOSTING_APPLICATION_EXIT = 0x20026
};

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
