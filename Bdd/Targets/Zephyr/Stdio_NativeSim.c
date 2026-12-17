/* C library retargeting for a Zephyr BDD target on native_sim.
 *
 * The C library is the host's, so stdout is the program's own and needs
 * nothing. stdin is the problem: a read of the host's would stop the whole
 * simulator until a line arrived, the Service thread included. It is replaced
 * by a stream that reads the board's console (BddTargetBoard.h), which sleeps
 * in Zephyr while it waits.
 *
 * What stdout holds is written before stdin is read, which is what puts a
 * prompt on the console. CR (0x0D) is taken as LF (0x0A).
 *
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetBoard.h"

#include <zephyr/init.h>

#include <stddef.h>
#include <stdio.h>
#include <sys/types.h>

static int ReplaceStdin(void);
static ssize_t ReadFromConsole(void* cookie, char* buffer, size_t size);

SYS_INIT(ReplaceStdin, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int ReplaceStdin(void)
{
    const cookie_io_functions_t functions = {.read = ReadFromConsole};
    FILE* console = fopencookie(NULL, "r", functions);
    if (console != NULL)
    {
        (void) setvbuf(console, NULL, _IONBF, 0U);
        stdin = console;
    }
    return 0;
}

static ssize_t ReadFromConsole(void* cookie, char* buffer, size_t size)
{
    (void) cookie;
    ssize_t count = 0;
    if (size > 0U)
    {
        (void) fflush(stdout);
        char byte = BddTargetBoard_ConsoleRead();
        buffer[0] = (byte == '\r') ? '\n' : byte;
        count = 1;
    }
    return count;
}
