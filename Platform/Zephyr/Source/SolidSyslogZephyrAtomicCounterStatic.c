/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrAtomicCounter.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullAtomicCounter.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrAtomicCounterErrors.h"
#include "SolidSyslogZephyrAtomicCounterPrivate.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogAtomicCounter;

static inline size_t ZephyrAtomicCounter_IndexFromHandle(const struct SolidSyslogAtomicCounter* base);
static inline void ZephyrAtomicCounter_CleanupAtIndex(size_t index, void* context);

static bool ZephyrAtomicCounter_InUse[SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE];
static struct SolidSyslogZephyrAtomicCounter ZephyrAtomicCounter_Pool[SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrAtomicCounter_Allocator = {
    ZephyrAtomicCounter_InUse,
    SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE
};

struct SolidSyslogAtomicCounter* SolidSyslogZephyrAtomicCounter_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrAtomicCounter_Allocator);
    struct SolidSyslogAtomicCounter* handle = SolidSyslogNullAtomicCounter_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrAtomicCounter_Allocator, index) == true)
    {
        SolidSyslogZephyrAtomicCounter_Initialise(&ZephyrAtomicCounter_Pool[index].Base);
        handle = &ZephyrAtomicCounter_Pool[index].Base;
    }
    else
    {
        ZephyrAtomicCounter_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_ATOMIC_COUNTER_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogZephyrAtomicCounter_Destroy(struct SolidSyslogAtomicCounter* base)
{
    size_t index = ZephyrAtomicCounter_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&ZephyrAtomicCounter_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &ZephyrAtomicCounter_Allocator,
                        index,
                        ZephyrAtomicCounter_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        ZephyrAtomicCounter_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_ATOMIC_COUNTER_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrAtomicCounter_IndexFromHandle(const struct SolidSyslogAtomicCounter* base)
{
    size_t result = SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrAtomicCounter_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrAtomicCounter_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrAtomicCounter_Cleanup(&ZephyrAtomicCounter_Pool[index].Base);
}
