/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrDatagram.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrDatagramErrors.h"
#include "SolidSyslogZephyrDatagramPrivate.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogDatagram;

static inline size_t ZephyrDatagram_IndexFromHandle(const struct SolidSyslogDatagram* base);
static inline void ZephyrDatagram_CleanupAtIndex(size_t index, void* context);

static bool ZephyrDatagram_InUse[SOLIDSYSLOG_DATAGRAM_POOL_SIZE];
static struct SolidSyslogZephyrDatagram ZephyrDatagram_Pool[SOLIDSYSLOG_DATAGRAM_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrDatagram_Allocator = {
    ZephyrDatagram_InUse,
    SOLIDSYSLOG_DATAGRAM_POOL_SIZE
};

struct SolidSyslogDatagram* SolidSyslogZephyrDatagram_Create(
    const struct SolidSyslogZephyrDatagramConfig* config
)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrDatagram_Allocator);
    struct SolidSyslogDatagram* handle = SolidSyslogNullDatagram_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrDatagram_Allocator, index) == true)
    {
        SolidSyslogZephyrDatagram_Initialise(&ZephyrDatagram_Pool[index].Base, config);
        handle = &ZephyrDatagram_Pool[index].Base;
    }
    else
    {
        ZephyrDatagram_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogZephyrDatagram_Destroy(struct SolidSyslogDatagram* base)
{
    size_t index = ZephyrDatagram_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&ZephyrDatagram_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &ZephyrDatagram_Allocator,
                        index,
                        ZephyrDatagram_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        ZephyrDatagram_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrDatagram_IndexFromHandle(const struct SolidSyslogDatagram* base)
{
    size_t result = SOLIDSYSLOG_DATAGRAM_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_DATAGRAM_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrDatagram_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrDatagram_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrDatagram_Cleanup(&ZephyrDatagram_Pool[index].Base);
}
