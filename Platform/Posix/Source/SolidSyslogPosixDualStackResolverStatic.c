/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixDualStackResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPosixDualStackResolverErrors.h"
#include "SolidSyslogPosixDualStackResolverPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogResolver;

static inline size_t PosixDualStackResolver_IndexFromHandle(const struct SolidSyslogResolver* base);
static inline void PosixDualStackResolver_CleanupAtIndex(size_t index, void* context);

static bool PosixDualStackResolver_InUse[SOLIDSYSLOG_RESOLVER_POOL_SIZE];
static struct SolidSyslogPosixDualStackResolver PosixDualStackResolver_Pool[SOLIDSYSLOG_RESOLVER_POOL_SIZE];
static struct SolidSyslogPoolAllocator PosixDualStackResolver_Allocator = {
    PosixDualStackResolver_InUse,
    SOLIDSYSLOG_RESOLVER_POOL_SIZE
};

struct SolidSyslogResolver* SolidSyslogPosixDualStackResolver_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&PosixDualStackResolver_Allocator);
    struct SolidSyslogResolver* handle = SolidSyslogNullResolver_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&PosixDualStackResolver_Allocator, index) == true)
    {
        SolidSyslogPosixDualStackResolver_Initialise(&PosixDualStackResolver_Pool[index].Base);
        handle = &PosixDualStackResolver_Pool[index].Base;
    }
    else
    {
        PosixDualStackResolver_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogPosixDualStackResolver_Destroy(struct SolidSyslogResolver* base)
{
    size_t index = PosixDualStackResolver_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&PosixDualStackResolver_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &PosixDualStackResolver_Allocator,
                        index,
                        PosixDualStackResolver_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        PosixDualStackResolver_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t PosixDualStackResolver_IndexFromHandle(const struct SolidSyslogResolver* base)
{
    size_t result = SOLIDSYSLOG_RESOLVER_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_RESOLVER_POOL_SIZE; poolIndex++)
    {
        if (base == &PosixDualStackResolver_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void PosixDualStackResolver_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogPosixDualStackResolver_Cleanup(&PosixDualStackResolver_Pool[index].Base);
}
