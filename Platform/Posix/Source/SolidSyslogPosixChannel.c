/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannel.h"

#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "SolidSyslogChannelCategories.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogNullChannel.h"
#include "SolidSyslogPosixChannelErrors.h"
#include "SolidSyslogPosixChannelPrivate.h"
#include "SolidSyslogPosixChannelWire.h"

struct SolidSyslogRequest;

const struct SolidSyslogErrorSource SolidSyslogPosixChannelErrorSource = {
    "PosixChannel",
    SolidSyslogChannelErrors_Name
};

static void PosixChannel_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request);
static uint32_t PosixChannel_TakeLost(struct SolidSyslogPosixChannel* self);
static void PosixChannel_AddLost(struct SolidSyslogPosixChannel* self, uint32_t count);

static inline struct SolidSyslogPosixChannel* PosixChannel_SelfFromBase(struct SolidSyslogChannel* base);

bool SolidSyslogPosixChannel_Initialise(
    struct SolidSyslogPosixChannel* self,
    const struct SolidSyslogPosixChannelConfig* config
)
{
    self->Base.Submit = PosixChannel_Submit;
    self->Base.GetAppName = config->GetAppName;
    self->Base.GetAppNameContext = config->GetAppNameContext;
    self->Base.GetProcessId = config->GetProcessId;
    self->Base.GetProcessIdContext = config->GetProcessIdContext;
    (void) memset(&self->Receiver, 0, sizeof(self->Receiver));
    self->Receiver.sun_family = AF_UNIX;
    (void) memcpy(self->Receiver.sun_path, config->SocketPath, strlen(config->SocketPath));
    self->Lost = 0U;
    self->Fd = socket(AF_UNIX, SOCK_DGRAM, 0);

    bool opened = (self->Fd >= 0);

    if (!opened)
    {
        SolidSyslog_ErrorWithNativeCode(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            &SolidSyslogPosixChannelErrorSource,
            SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED,
            (int32_t) SOLIDSYSLOG_CHANNEL_ERROR_SOCKET_FAILED,
            (int32_t) errno
        );
    }
    else
    {
        (void) pthread_mutex_init(&self->LostLock, NULL);
    }

    return opened;
}

void SolidSyslogPosixChannel_Cleanup(struct SolidSyslogChannel* base)
{
    struct SolidSyslogPosixChannel* self = PosixChannel_SelfFromBase(base);

    (void) close(self->Fd);
    (void) pthread_mutex_destroy(&self->LostLock);
    /* The Null channel's content, so a call through a destroyed handle is
     * carried nowhere. */
    *base = *SolidSyslogNullChannel_Get();
}

/* The datagram is built on the calling thread's stack and addressed as it is
 * sent, so a receiver that starts again is reached without a connection. A
 * request that could not be sent is counted, and the count goes with the
 * next request: taken before the send, and put back if that fails too. */
static void PosixChannel_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request)
{
    struct SolidSyslogPosixChannel* self = PosixChannel_SelfFromBase(base);
    uint8_t datagram[SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES];
    uint32_t carried = PosixChannel_TakeLost(self);
    size_t length = SolidSyslogPosixChannelWire_Encode(request, carried, datagram);
    ssize_t sent = sendto(
        self->Fd,
        datagram,
        length,
        MSG_DONTWAIT | MSG_NOSIGNAL,
        (const struct sockaddr*) &self->Receiver,
        (socklen_t) sizeof(self->Receiver)
    );

    if (sent < 0)
    {
        PosixChannel_AddLost(self, carried + 1U);
    }
}

/* The count is all that the threads logging through a channel share, so the
 * lock is held for it alone and never across a send. */
static uint32_t PosixChannel_TakeLost(struct SolidSyslogPosixChannel* self)
{
    (void) pthread_mutex_lock(&self->LostLock);

    uint32_t taken = self->Lost;

    self->Lost = 0U;
    (void) pthread_mutex_unlock(&self->LostLock);

    return taken;
}

static void PosixChannel_AddLost(struct SolidSyslogPosixChannel* self, uint32_t count)
{
    (void) pthread_mutex_lock(&self->LostLock);
    self->Lost += count;
    (void) pthread_mutex_unlock(&self->LostLock);
}

static inline struct SolidSyslogPosixChannel* PosixChannel_SelfFromBase(struct SolidSyslogChannel* base)
{
    return (struct SolidSyslogPosixChannel*) base;
}
