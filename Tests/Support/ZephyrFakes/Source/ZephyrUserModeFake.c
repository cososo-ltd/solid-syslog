#include "ZephyrUserModeFake.h"

#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include <zephyr/internal/syscall_handler.h>

enum
{
    MAX_READ_CHECKS = 8
};

struct ReadCheck
{
    const void* Address;
    size_t Size;
};

static bool userMode;
static bool failNextCopy;
static bool overwriteSourceAfterCopy;
static unsigned copyCallCount;
static const void* lastCopySource;
static size_t lastCopySize;
static const void* deniedAddress;
static unsigned readCheckCallCount;
static struct ReadCheck readChecks[MAX_READ_CHECKS];
static unsigned oopsCallCount;
static jmp_buf trapFrame;

void ZephyrUserModeFake_Reset(void)
{
    userMode = false;
    failNextCopy = false;
    overwriteSourceAfterCopy = false;
    copyCallCount = 0;
    lastCopySource = NULL;
    lastCopySize = 0;
    deniedAddress = NULL;
    readCheckCallCount = 0;
    oopsCallCount = 0;
}

void ZephyrUserModeFake_EnterUserMode(void)
{
    userMode = true;
}

bool ZephyrUserModeFake_IsUserMode(void)
{
    return userMode;
}

void ZephyrUserModeFake_FailNextCopy(void)
{
    failNextCopy = true;
}

void ZephyrUserModeFake_OverwriteSourceAfterCopy(void)
{
    overwriteSourceAfterCopy = true;
}

unsigned ZephyrUserModeFake_CopyCallCount(void)
{
    return copyCallCount;
}

const void* ZephyrUserModeFake_LastCopySource(void)
{
    return lastCopySource;
}

size_t ZephyrUserModeFake_LastCopySize(void)
{
    return lastCopySize;
}

void ZephyrUserModeFake_DenyReadAt(const void* address)
{
    deniedAddress = address;
}

unsigned ZephyrUserModeFake_ReadCheckCallCount(void)
{
    return readCheckCallCount;
}

bool ZephyrUserModeFake_ReadWasChecked(const void* address, size_t size)
{
    bool checked = false;

    for (unsigned i = 0; (i < readCheckCallCount) && (i < (unsigned) MAX_READ_CHECKS); i++)
    {
        if ((readChecks[i].Address == address) && (readChecks[i].Size == size))
        {
            checked = true;
        }
    }

    return checked;
}

unsigned ZephyrUserModeFake_OopsCallCount(void)
{
    return oopsCallCount;
}

jmp_buf* ZephyrUserModeFake_TrapFrame(void)
{
    return &trapFrame;
}

int k_usermode_from_copy(void* dst, const void* src, size_t size)
{
    int result = 0;

    copyCallCount++;
    lastCopySource = src;
    lastCopySize = size;

    if (failNextCopy)
    {
        failNextCopy = false;
        result = 14; /* EFAULT */
    }
    else
    {
        (void) memcpy(dst, src, size);
        if (overwriteSourceAfterCopy)
        {
            /* The caller owns the source, and here it is never a const object. */
            (void) memset((void*) src, 0, size);
        }
    }

    return result;
}

bool ZephyrUserModeFake_MemoryReadDenied(const void* address, size_t size)
{
    if (readCheckCallCount < (unsigned) MAX_READ_CHECKS)
    {
        readChecks[readCheckCallCount].Address = address;
        readChecks[readCheckCallCount].Size = size;
    }
    readCheckCallCount++;

    return (address == deniedAddress);
}

void ZephyrUserModeFake_OopsIf(bool isFault)
{
    if (isFault)
    {
        oopsCallCount++;
        longjmp(trapFrame, 1);
    }
}
