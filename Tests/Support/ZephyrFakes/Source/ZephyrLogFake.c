#include "ZephyrLogFake.h"

#include <stdarg.h>
#include <stdio.h>

enum
{
    LOG_FAKE_TEXT_SIZE = 256
};

static int logFakeWriteCount;
static int logFakeLastLevel;
static char logFakeLastText[LOG_FAKE_TEXT_SIZE];

void ZephyrLogFake_Reset(void)
{
    logFakeWriteCount = 0;
    logFakeLastLevel = 0;
    logFakeLastText[0] = '\0';
}

void ZephyrLogFake_Write(int level, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    (void) vsnprintf(logFakeLastText, sizeof(logFakeLastText), format, arguments);
    va_end(arguments);
    logFakeLastLevel = level;
    logFakeWriteCount++;
}

int ZephyrLogFake_WriteCount(void)
{
    return logFakeWriteCount;
}

int ZephyrLogFake_LastLevel(void)
{
    return logFakeLastLevel;
}

const char* ZephyrLogFake_LastText(void)
{
    return logFakeLastText;
}
