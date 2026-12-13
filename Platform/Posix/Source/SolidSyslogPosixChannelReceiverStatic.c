/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannelReceiver.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPosixChannelReceiverPrivate.h"
#include "SolidSyslogTunables.h"

static bool PosixChannelReceiver_InUse[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslogPosixChannelReceiver PosixChannelReceiver_Pool[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslogPoolAllocator PosixChannelReceiver_Allocator = {
    PosixChannelReceiver_InUse,
    SOLIDSYSLOG_CHANNEL_POOL_SIZE
};

struct SolidSyslogPosixChannelReceiver* SolidSyslogPosixChannelReceiver_Create(
    const struct SolidSyslogPosixChannelReceiverConfig* config
)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&PosixChannelReceiver_Allocator);

    SolidSyslogPosixChannelReceiver_Initialise(&PosixChannelReceiver_Pool[index], config);

    return &PosixChannelReceiver_Pool[index];
}

void SolidSyslogPosixChannelReceiver_Destroy(struct SolidSyslogPosixChannelReceiver* receiver)
{
    (void) receiver;
    (void) SolidSyslogPoolAllocator_FreeIfInUse(&PosixChannelReceiver_Allocator, 0U, NULL, NULL);
}
