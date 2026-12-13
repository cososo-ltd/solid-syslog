/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannelReceiver.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogError.h"
#include "SolidSyslogPosixChannelReceiverErrors.h"
#include "SolidSyslogPosixChannelReceiverPrivate.h"
#include "SolidSyslogPosixChannelWire.h"
#include "SolidSyslogRequest.h"

const struct SolidSyslogErrorSource SolidSyslogPosixChannelReceiverErrorSource = {
    "PosixChannelReceiver",
    SolidSyslogChannelErrors_Name
};

void SolidSyslogPosixChannelReceiver_Initialise(
    struct SolidSyslogPosixChannelReceiver* self,
    const struct SolidSyslogPosixChannelReceiverConfig* config
)
{
    self->Logger = config->Logger;
    (void) memset(&self->Address, 0, sizeof(self->Address));
    self->Address.sun_family = AF_UNIX;
    (void) memcpy(self->Address.sun_path, config->SocketPath, strlen(config->SocketPath));
    self->Fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    /* A socket's mode before it is bound is the most its file is created
     * with, so the file never exists with wider permissions than asked. The
     * process's umask can still narrow it, which the chmod puts right. */
    (void) fchmod(self->Fd, (mode_t) config->Mode);
    (void) unlink(self->Address.sun_path);
    (void) bind(self->Fd, (const struct sockaddr*) &self->Address, (socklen_t) sizeof(self->Address));
    (void) chmod(self->Address.sun_path, (mode_t) config->Mode);
}

bool SolidSyslogPosixChannelReceiver_Service(struct SolidSyslogPosixChannelReceiver* receiver)
{
    ssize_t received = recv(receiver->Fd, receiver->Datagram, sizeof(receiver->Datagram), MSG_DONTWAIT);
    bool taken = (received >= 0);

    if (taken)
    {
        struct SolidSyslogRequest request;

        SolidSyslogPosixChannelWire_Decode(receiver->Datagram, &request);
        SolidSyslog_LogRequest(receiver->Logger, &request);
    }

    return taken;
}
