/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannel.h"

#include <errno.h>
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

    return opened;
}

void SolidSyslogPosixChannel_Cleanup(struct SolidSyslogChannel* base)
{
    (void) close(PosixChannel_SelfFromBase(base)->Fd);
    /* The Null channel's content, so a call through a destroyed handle is
     * carried nowhere. */
    *base = *SolidSyslogNullChannel_Get();
}

/* The datagram is built on the calling thread's stack and addressed as it is
 * sent, so threads share the channel without a lock and a receiver that
 * starts again is reached without one. */
static void PosixChannel_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request)
{
    struct SolidSyslogPosixChannel* self = PosixChannel_SelfFromBase(base);
    uint8_t datagram[SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES];
    uint32_t carried = self->Lost;

    self->Lost = 0U;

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
        self->Lost += carried + 1U;
    }
}

static inline struct SolidSyslogPosixChannel* PosixChannel_SelfFromBase(struct SolidSyslogChannel* base)
{
    return (struct SolidSyslogPosixChannel*) base;
}
