/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogWinsockDualStackResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogWinsockDualStackResolverErrors.h"
#include "SolidSyslogWinsockDualStackResolverPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogResolver;

static inline size_t WinsockDualStackResolver_IndexFromHandle(const struct SolidSyslogResolver* base);
static inline void WinsockDualStackResolver_CleanupAtIndex(size_t index, void* context);

static bool WinsockDualStackResolver_InUse[SOLIDSYSLOG_RESOLVER_POOL_SIZE];
static struct SolidSyslogWinsockDualStackResolver WinsockDualStackResolver_Pool[SOLIDSYSLOG_RESOLVER_POOL_SIZE];
static struct SolidSyslogPoolAllocator WinsockDualStackResolver_Allocator = {
    WinsockDualStackResolver_InUse,
    SOLIDSYSLOG_RESOLVER_POOL_SIZE
};

struct SolidSyslogResolver* SolidSyslogWinsockDualStackResolver_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&WinsockDualStackResolver_Allocator);
    struct SolidSyslogResolver* handle = SolidSyslogNullResolver_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&WinsockDualStackResolver_Allocator, index) == true)
    {
        SolidSyslogWinsockDualStackResolver_Initialise(&WinsockDualStackResolver_Pool[index].Base);
        handle = &WinsockDualStackResolver_Pool[index].Base;
    }
    else
    {
        WinsockDualStackResolver_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogWinsockDualStackResolver_Destroy(struct SolidSyslogResolver* base)
{
    size_t index = WinsockDualStackResolver_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&WinsockDualStackResolver_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &WinsockDualStackResolver_Allocator,
                        index,
                        WinsockDualStackResolver_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        WinsockDualStackResolver_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t WinsockDualStackResolver_IndexFromHandle(const struct SolidSyslogResolver* base)
{
    size_t result = SOLIDSYSLOG_RESOLVER_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_RESOLVER_POOL_SIZE; poolIndex++)
    {
        if (base == &WinsockDualStackResolver_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void WinsockDualStackResolver_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogWinsockDualStackResolver_Cleanup(&WinsockDualStackResolver_Pool[index].Base);
}
