/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannel.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPosixChannelPrivate.h"
#include "SolidSyslogTunables.h"

static bool PosixChannel_InUse[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslogPosixChannel PosixChannel_Pool[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslogPoolAllocator PosixChannel_Allocator = {PosixChannel_InUse, SOLIDSYSLOG_CHANNEL_POOL_SIZE};

struct SolidSyslogChannel* SolidSyslogPosixChannel_Create(const struct SolidSyslogPosixChannelConfig* config)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&PosixChannel_Allocator);

    SolidSyslogPosixChannel_Initialise(&PosixChannel_Pool[index], config);

    return &PosixChannel_Pool[index].Base;
}

void SolidSyslogPosixChannel_Destroy(struct SolidSyslogChannel* base)
{
    (void) base;
    (void) SolidSyslogPoolAllocator_FreeIfInUse(&PosixChannel_Allocator, 0U, NULL, NULL);
}
