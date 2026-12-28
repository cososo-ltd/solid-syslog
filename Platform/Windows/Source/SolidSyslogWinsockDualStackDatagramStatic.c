/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogWinsockDualStackDatagram.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogWinsockDualStackDatagramErrors.h"
#include "SolidSyslogWinsockDualStackDatagramPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogDatagram;

static inline size_t WinsockDualStackDatagram_IndexFromHandle(const struct SolidSyslogDatagram* base);
static inline void WinsockDualStackDatagram_CleanupAtIndex(size_t index, void* context);

static bool WinsockDualStackDatagram_InUse[SOLIDSYSLOG_DATAGRAM_POOL_SIZE];
static struct SolidSyslogWinsockDualStackDatagram WinsockDualStackDatagram_Pool[SOLIDSYSLOG_DATAGRAM_POOL_SIZE];
static struct SolidSyslogPoolAllocator WinsockDualStackDatagram_Allocator = {
    WinsockDualStackDatagram_InUse,
    SOLIDSYSLOG_DATAGRAM_POOL_SIZE
};

struct SolidSyslogDatagram* SolidSyslogWinsockDualStackDatagram_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&WinsockDualStackDatagram_Allocator);
    struct SolidSyslogDatagram* handle = SolidSyslogNullDatagram_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&WinsockDualStackDatagram_Allocator, index) == true)
    {
        SolidSyslogWinsockDualStackDatagram_Initialise(&WinsockDualStackDatagram_Pool[index].Base);
        handle = &WinsockDualStackDatagram_Pool[index].Base;
    }
    else
    {
        WinsockDualStackDatagram_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogWinsockDualStackDatagram_Destroy(struct SolidSyslogDatagram* base)
{
    size_t index = WinsockDualStackDatagram_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&WinsockDualStackDatagram_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &WinsockDualStackDatagram_Allocator,
                        index,
                        WinsockDualStackDatagram_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        WinsockDualStackDatagram_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t WinsockDualStackDatagram_IndexFromHandle(const struct SolidSyslogDatagram* base)
{
    size_t result = SOLIDSYSLOG_DATAGRAM_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_DATAGRAM_POOL_SIZE; poolIndex++)
    {
        if (base == &WinsockDualStackDatagram_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void WinsockDualStackDatagram_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogWinsockDualStackDatagram_Cleanup(&WinsockDualStackDatagram_Pool[index].Base);
}
