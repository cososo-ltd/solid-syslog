/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "lwip/opt.h"

#if LWIP_SOCKET && LWIP_DNS && LWIP_IPV6

#include "SolidSyslogLwipSocketDualStackResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipSocketDualStackResolverErrors.h"
#include "SolidSyslogLwipSocketDualStackResolverPrivate.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogResolver;

static inline size_t LwipSocketDualStackResolver_IndexFromHandle(const struct SolidSyslogResolver* base);
static inline void LwipSocketDualStackResolver_CleanupAtIndex(size_t index, void* context);

static bool LwipSocketDualStackResolver_InUse[SOLIDSYSLOG_RESOLVER_POOL_SIZE];
static struct SolidSyslogLwipSocketDualStackResolver LwipSocketDualStackResolver_Pool[SOLIDSYSLOG_RESOLVER_POOL_SIZE];
static struct SolidSyslogPoolAllocator LwipSocketDualStackResolver_Allocator = {
    LwipSocketDualStackResolver_InUse,
    SOLIDSYSLOG_RESOLVER_POOL_SIZE
};

struct SolidSyslogResolver* SolidSyslogLwipSocketDualStackResolver_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&LwipSocketDualStackResolver_Allocator);
    struct SolidSyslogResolver* handle = SolidSyslogNullResolver_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&LwipSocketDualStackResolver_Allocator, index) == true)
    {
        SolidSyslogLwipSocketDualStackResolver_Initialise(&LwipSocketDualStackResolver_Pool[index].Base);
        handle = &LwipSocketDualStackResolver_Pool[index].Base;
    }
    else
    {
        LwipSocketDualStackResolver_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogLwipSocketDualStackResolver_Destroy(struct SolidSyslogResolver* base)
{
    size_t index = LwipSocketDualStackResolver_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&LwipSocketDualStackResolver_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &LwipSocketDualStackResolver_Allocator,
                        index,
                        LwipSocketDualStackResolver_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        LwipSocketDualStackResolver_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t LwipSocketDualStackResolver_IndexFromHandle(const struct SolidSyslogResolver* base)
{
    size_t result = SOLIDSYSLOG_RESOLVER_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_RESOLVER_POOL_SIZE; poolIndex++)
    {
        if (base == &LwipSocketDualStackResolver_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void LwipSocketDualStackResolver_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogLwipSocketDualStackResolver_Cleanup(&LwipSocketDualStackResolver_Pool[index].Base);
}

#else

/* ISO C forbids an empty translation unit. */
typedef int LwipSocketDualStackResolverStatic_EmptyTranslationUnit;

#endif /* LWIP_SOCKET && LWIP_DNS && LWIP_IPV6 */
