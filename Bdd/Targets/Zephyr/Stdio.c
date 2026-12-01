/* C library retargeting for the Zephyr BDD target.
 *
 * Zephyr's C library hands stdout over a byte at a time. The bytes are gathered
 * here into a line, and the line is written to the board's console
 * (BddTargetBoard.h) under the console lock from BddTargetOsPrimitives.h, so a
 * line from the interactive thread and one the Service thread sends through
 * write() cannot interleave. A line still being gathered is written before
 * stdin is read, which is what puts a prompt on the console.
 *
 * stdin blocks until the console has a byte. CR (0x0D) is taken as LF (0x0A),
 * so a terminal that sends carriage-return on Enter still ends fgets, and each
 * byte is echoed.
 *
 * The lock keeps one write whole. It does not make stdio shareable, which is
 * why the pipeline keeps the Service thread's output out of stdio altogether.
 *
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetBoard.h"
#include "BddTargetOsPrimitives.h"

#include <zephyr/init.h>
#include <zephyr/sys/libc-hooks.h>

#include <stddef.h>
#include <sys/types.h>
#include <unistd.h>

enum
{
    STDOUT_LINE_CAPACITY = 256
};

/* Zephyr's C library defines this, and declares it in no header. */
void __stdin_hook_install(unsigned char (*hook)(void));

static char stdoutLine[STDOUT_LINE_CAPACITY];
static size_t stdoutLength;

static int InstallHooks(void);
static int PutToStdout(int character);
static void WriteStdoutLine(void);
static unsigned char GetFromStdin(void);
static void WriteWhole(const char* text, size_t length);

/* After the console driver's own hooks, which this replaces. */
SYS_INIT(InstallHooks, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int InstallHooks(void)
{
    __stdout_hook_install(PutToStdout);
    __stdin_hook_install(GetFromStdin);
    return 0;
}

static int PutToStdout(int character)
{
    stdoutLine[stdoutLength] = (char) character;
    stdoutLength++;
    if ((character == '\n') || (stdoutLength == sizeof(stdoutLine)))
    {
        WriteStdoutLine();
    }
    return character;
}

static void WriteStdoutLine(void)
{
    if (stdoutLength > 0U)
    {
        WriteWhole(stdoutLine, stdoutLength);
        stdoutLength = 0U;
    }
}

static void WriteWhole(const char* text, size_t length)
{
    BddTargetOsPrimitives_LockConsole();
    BddTargetBoard_ConsoleWrite(text, length);
    BddTargetOsPrimitives_UnlockConsole();
}

static unsigned char GetFromStdin(void)
{
    WriteStdoutLine();
    char byte = BddTargetBoard_ConsoleRead();
    if (byte == '\r')
    {
        byte = '\n';
    }
    if (byte == '\n')
    {
        WriteWhole("\r\n", 2U);
    }
    else
    {
        WriteWhole(&byte, 1U);
    }
    return (unsigned char) byte;
}

ssize_t write(int file, const void* buffer, size_t length)
{
    (void) file;
    if (length > 0U)
    {
        WriteWhole(buffer, length);
    }
    return (ssize_t) length;
}
