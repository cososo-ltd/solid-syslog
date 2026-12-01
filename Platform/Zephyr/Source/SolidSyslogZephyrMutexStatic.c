/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrMutex.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullMutex.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrMutexErrors.h"
#include "SolidSyslogZephyrMutexPrivate.h"

struct SolidSyslogMutex;

static inline size_t ZephyrMutex_IndexFromHandle(const struct SolidSyslogMutex* base);
static inline void ZephyrMutex_CleanupAtIndex(size_t index, void* context);

static bool ZephyrMutex_InUse[SOLIDSYSLOG_MUTEX_POOL_SIZE];
static struct SolidSyslogZephyrMutex ZephyrMutex_Pool[SOLIDSYSLOG_MUTEX_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrMutex_Allocator = {ZephyrMutex_InUse, SOLIDSYSLOG_MUTEX_POOL_SIZE};

struct SolidSyslogMutex* SolidSyslogZephyrMutex_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrMutex_Allocator);
    struct SolidSyslogMutex* handle = SolidSyslogNullMutex_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrMutex_Allocator, index) == true)
    {
        SolidSyslogZephyrMutex_Initialise(&ZephyrMutex_Pool[index].Base);
        handle = &ZephyrMutex_Pool[index].Base;
    }
    else
    {
        ZephyrMutex_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_MUTEX_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogZephyrMutex_Destroy(struct SolidSyslogMutex* base)
{
    size_t index = ZephyrMutex_IndexFromHandle(base);
    bool released =
        SolidSyslogPoolAllocator_IndexIsValid(&ZephyrMutex_Allocator, index) &&
        SolidSyslogPoolAllocator_FreeIfInUse(&ZephyrMutex_Allocator, index, ZephyrMutex_CleanupAtIndex, NULL);
    if (!released)
    {
        ZephyrMutex_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_MUTEX_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrMutex_IndexFromHandle(const struct SolidSyslogMutex* base)
{
    size_t result = SOLIDSYSLOG_MUTEX_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_MUTEX_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrMutex_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrMutex_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrMutex_Cleanup(&ZephyrMutex_Pool[index].Base);
}
