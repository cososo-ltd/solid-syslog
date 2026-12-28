/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "lwip/opt.h"

#if LWIP_SOCKET && LWIP_UDP && LWIP_IPV6

#include "SolidSyslogLwipSocketDualStackDatagram.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipSocketDualStackDatagramErrors.h"
#include "SolidSyslogLwipSocketDualStackDatagramPrivate.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogDatagram;

static inline size_t LwipSocketDualStackDatagram_IndexFromHandle(const struct SolidSyslogDatagram* base);
static inline void LwipSocketDualStackDatagram_CleanupAtIndex(size_t index, void* context);

static bool LwipSocketDualStackDatagram_InUse[SOLIDSYSLOG_DATAGRAM_POOL_SIZE];
static struct SolidSyslogLwipSocketDualStackDatagram LwipSocketDualStackDatagram_Pool[SOLIDSYSLOG_DATAGRAM_POOL_SIZE];
static struct SolidSyslogPoolAllocator LwipSocketDualStackDatagram_Allocator = {
    LwipSocketDualStackDatagram_InUse,
    SOLIDSYSLOG_DATAGRAM_POOL_SIZE
};

struct SolidSyslogDatagram* SolidSyslogLwipSocketDualStackDatagram_Create(
    const struct SolidSyslogLwipSocketDualStackDatagramConfig* config
)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&LwipSocketDualStackDatagram_Allocator);
    struct SolidSyslogDatagram* handle = SolidSyslogNullDatagram_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&LwipSocketDualStackDatagram_Allocator, index) == true)
    {
        SolidSyslogLwipSocketDualStackDatagram_Initialise(&LwipSocketDualStackDatagram_Pool[index].Base, config);
        handle = &LwipSocketDualStackDatagram_Pool[index].Base;
    }
    else
    {
        LwipSocketDualStackDatagram_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogLwipSocketDualStackDatagram_Destroy(struct SolidSyslogDatagram* base)
{
    size_t index = LwipSocketDualStackDatagram_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&LwipSocketDualStackDatagram_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &LwipSocketDualStackDatagram_Allocator,
                        index,
                        LwipSocketDualStackDatagram_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        LwipSocketDualStackDatagram_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t LwipSocketDualStackDatagram_IndexFromHandle(const struct SolidSyslogDatagram* base)
{
    size_t result = SOLIDSYSLOG_DATAGRAM_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_DATAGRAM_POOL_SIZE; poolIndex++)
    {
        if (base == &LwipSocketDualStackDatagram_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void LwipSocketDualStackDatagram_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogLwipSocketDualStackDatagram_Cleanup(&LwipSocketDualStackDatagram_Pool[index].Base);
}

#else

/* ISO C forbids an empty translation unit. */
typedef int LwipSocketDualStackDatagramStatic_EmptyTranslationUnit;

#endif /* LWIP_SOCKET && LWIP_UDP && LWIP_IPV6 */
