/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixDualStackDatagram.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPosixDualStackDatagramErrors.h"
#include "SolidSyslogPosixDualStackDatagramPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogDatagram;

static inline size_t PosixDualStackDatagram_IndexFromHandle(const struct SolidSyslogDatagram* base);
static inline void PosixDualStackDatagram_CleanupAtIndex(size_t index, void* context);

static bool PosixDualStackDatagram_InUse[SOLIDSYSLOG_DATAGRAM_POOL_SIZE];
static struct SolidSyslogPosixDualStackDatagram PosixDualStackDatagram_Pool[SOLIDSYSLOG_DATAGRAM_POOL_SIZE];
static struct SolidSyslogPoolAllocator PosixDualStackDatagram_Allocator = {
    PosixDualStackDatagram_InUse,
    SOLIDSYSLOG_DATAGRAM_POOL_SIZE
};

struct SolidSyslogDatagram* SolidSyslogPosixDualStackDatagram_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&PosixDualStackDatagram_Allocator);
    struct SolidSyslogDatagram* handle = SolidSyslogNullDatagram_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&PosixDualStackDatagram_Allocator, index) == true)
    {
        SolidSyslogPosixDualStackDatagram_Initialise(&PosixDualStackDatagram_Pool[index].Base);
        handle = &PosixDualStackDatagram_Pool[index].Base;
    }
    else
    {
        PosixDualStackDatagram_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogPosixDualStackDatagram_Destroy(struct SolidSyslogDatagram* base)
{
    size_t index = PosixDualStackDatagram_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&PosixDualStackDatagram_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &PosixDualStackDatagram_Allocator,
                        index,
                        PosixDualStackDatagram_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        PosixDualStackDatagram_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t PosixDualStackDatagram_IndexFromHandle(const struct SolidSyslogDatagram* base)
{
    size_t result = SOLIDSYSLOG_DATAGRAM_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_DATAGRAM_POOL_SIZE; poolIndex++)
    {
        if (base == &PosixDualStackDatagram_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void PosixDualStackDatagram_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogPosixDualStackDatagram_Cleanup(&PosixDualStackDatagram_Pool[index].Base);
}
