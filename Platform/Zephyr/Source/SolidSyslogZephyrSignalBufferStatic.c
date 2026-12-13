/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrSignalBuffer.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullBuffer.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrSignalBufferErrors.h"
#include "SolidSyslogZephyrSignalBufferPrivate.h"

struct SolidSyslogBuffer;
struct k_sem;

static inline size_t ZephyrSignalBuffer_IndexFromHandle(const struct SolidSyslogBuffer* base);
static inline void ZephyrSignalBuffer_CleanupAtIndex(size_t index, void* context);

static bool ZephyrSignalBuffer_InUse[SOLIDSYSLOG_SIGNAL_BUFFER_POOL_SIZE];
static struct SolidSyslogZephyrSignalBuffer ZephyrSignalBuffer_Pool[SOLIDSYSLOG_SIGNAL_BUFFER_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrSignalBuffer_Allocator = {
    ZephyrSignalBuffer_InUse,
    SOLIDSYSLOG_SIGNAL_BUFFER_POOL_SIZE
};

struct SolidSyslogBuffer* SolidSyslogZephyrSignalBuffer_Create(struct SolidSyslogBuffer* inner, struct k_sem* signal)
{
    struct SolidSyslogBuffer* handle = SolidSyslogNullBuffer_Get();
    if (inner == NULL)
    {
        ZephyrSignalBuffer_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_NULL_INNER
        );
    }
    else if (signal == NULL)
    {
        ZephyrSignalBuffer_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_NULL_SIGNAL
        );
    }
    else
    {
        size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrSignalBuffer_Allocator);
        if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrSignalBuffer_Allocator, index) == true)
        {
            SolidSyslogZephyrSignalBuffer_Initialise(&ZephyrSignalBuffer_Pool[index].Base, inner, signal);
            handle = &ZephyrSignalBuffer_Pool[index].Base;
        }
        else
        {
            ZephyrSignalBuffer_Report(
                SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
                SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
                SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_POOL_EXHAUSTED
            );
        }
    }
    return handle;
}

void SolidSyslogZephyrSignalBuffer_Destroy(struct SolidSyslogBuffer* base)
{
    size_t index = ZephyrSignalBuffer_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&ZephyrSignalBuffer_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &ZephyrSignalBuffer_Allocator,
                        index,
                        ZephyrSignalBuffer_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        ZephyrSignalBuffer_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrSignalBuffer_IndexFromHandle(const struct SolidSyslogBuffer* base)
{
    size_t result = SOLIDSYSLOG_SIGNAL_BUFFER_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_SIGNAL_BUFFER_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrSignalBuffer_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrSignalBuffer_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrSignalBuffer_Cleanup(&ZephyrSignalBuffer_Pool[index].Base);
}
