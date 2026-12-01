/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrResolverErrors.h"
#include "SolidSyslogZephyrResolverPrivate.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogResolver;

static inline size_t ZephyrResolver_IndexFromHandle(const struct SolidSyslogResolver* base);
static inline void ZephyrResolver_CleanupAtIndex(size_t index, void* context);

static bool ZephyrResolver_InUse[SOLIDSYSLOG_RESOLVER_POOL_SIZE];
static struct SolidSyslogZephyrResolver ZephyrResolver_Pool[SOLIDSYSLOG_RESOLVER_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrResolver_Allocator = {
    ZephyrResolver_InUse,
    SOLIDSYSLOG_RESOLVER_POOL_SIZE
};

struct SolidSyslogResolver* SolidSyslogZephyrResolver_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrResolver_Allocator);
    struct SolidSyslogResolver* handle = SolidSyslogNullResolver_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrResolver_Allocator, index) == true)
    {
        SolidSyslogZephyrResolver_Initialise(&ZephyrResolver_Pool[index].Base);
        handle = &ZephyrResolver_Pool[index].Base;
    }
    else
    {
        ZephyrResolver_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogZephyrResolver_Destroy(struct SolidSyslogResolver* base)
{
    size_t index = ZephyrResolver_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&ZephyrResolver_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &ZephyrResolver_Allocator,
                        index,
                        ZephyrResolver_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        ZephyrResolver_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrResolver_IndexFromHandle(const struct SolidSyslogResolver* base)
{
    size_t result = SOLIDSYSLOG_RESOLVER_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_RESOLVER_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrResolver_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrResolver_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrResolver_Cleanup(&ZephyrResolver_Pool[index].Base);
}
