/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannel.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>

#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogError.h"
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

void SolidSyslogPosixChannel_Initialise(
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
    self->Fd = socket(AF_UNIX, SOCK_DGRAM, 0);
}

/* The datagram is built on the calling thread's stack and addressed as it is
 * sent, so threads share the channel without a lock and a receiver that
 * starts again is reached without one. */
static void PosixChannel_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request)
{
    const struct SolidSyslogPosixChannel* self = PosixChannel_SelfFromBase(base);
    uint8_t datagram[SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES];
    size_t length = SolidSyslogPosixChannelWire_Encode(request, datagram);

    (void) sendto(
        self->Fd,
        datagram,
        length,
        MSG_DONTWAIT | MSG_NOSIGNAL,
        (const struct sockaddr*) &self->Receiver,
        (socklen_t) sizeof(self->Receiver)
    );
}

static inline struct SolidSyslogPosixChannel* PosixChannel_SelfFromBase(struct SolidSyslogChannel* base)
{
    return (struct SolidSyslogPosixChannel*) base;
}
