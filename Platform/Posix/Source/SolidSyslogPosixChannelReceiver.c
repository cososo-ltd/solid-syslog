/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannelReceiver.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#include "SolidSyslogChannelCategories.h"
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

static bool PosixChannelReceiver_BindWithMode(struct SolidSyslogPosixChannelReceiver* self, mode_t mode);
static inline bool PosixChannelReceiver_RemoveFile(const struct SolidSyslogPosixChannelReceiver* self);
static inline void PosixChannelReceiver_ReportCreateFailure(enum SolidSyslogChannelErrors code);
static void PosixChannelReceiver_Close(struct SolidSyslogPosixChannelReceiver* self);
static inline bool PosixChannelReceiver_HasSocket(const struct SolidSyslogPosixChannelReceiver* receiver);

bool SolidSyslogPosixChannelReceiver_Initialise(
    struct SolidSyslogPosixChannelReceiver* self,
    const struct SolidSyslogPosixChannelReceiverConfig* config
)
{
    self->Logger = config->Logger;
    (void) memset(&self->Address, 0, sizeof(self->Address));
    self->Address.sun_family = AF_UNIX;
    (void) memcpy(self->Address.sun_path, config->SocketPath, strlen(config->SocketPath));
    self->IsBound = false;
    self->Fd = socket(AF_UNIX, SOCK_DGRAM, 0);

    bool ok = PosixChannelReceiver_HasSocket(self);

    if (!ok)
    {
        PosixChannelReceiver_ReportCreateFailure(SOLIDSYSLOG_CHANNEL_ERROR_SOCKET_FAILED);
    }
    else if (!PosixChannelReceiver_BindWithMode(self, (mode_t) config->Mode))
    {
        PosixChannelReceiver_Close(self);
        ok = false;
    }
    else
    {
        /* Open and bound. */
    }

    return ok;
}

/* A socket's mode before it is bound is the most its file is created with,
 * so the file never exists with wider permissions than asked. The process's
 * umask can still narrow it, which the chmod puts right. */
static bool PosixChannelReceiver_BindWithMode(struct SolidSyslogPosixChannelReceiver* self, mode_t mode)
{
    bool ok = false;

    if (fchmod(self->Fd, mode) != 0)
    {
        PosixChannelReceiver_ReportCreateFailure(SOLIDSYSLOG_CHANNEL_ERROR_SET_MODE_FAILED);
    }
    else if (!PosixChannelReceiver_RemoveFile(self))
    {
        PosixChannelReceiver_ReportCreateFailure(SOLIDSYSLOG_CHANNEL_ERROR_REMOVE_FAILED);
    }
    else if (bind(self->Fd, (const struct sockaddr*) &self->Address, (socklen_t) sizeof(self->Address)) != 0)
    {
        PosixChannelReceiver_ReportCreateFailure(SOLIDSYSLOG_CHANNEL_ERROR_BIND_FAILED);
    }
    else
    {
        self->IsBound = true;
        ok = (chmod(self->Address.sun_path, mode) == 0);
        if (!ok)
        {
            PosixChannelReceiver_ReportCreateFailure(SOLIDSYSLOG_CHANNEL_ERROR_SET_MODE_FAILED);
        }
    }

    return ok;
}

/* No file at the path is what a first start finds. */
static inline bool PosixChannelReceiver_RemoveFile(const struct SolidSyslogPosixChannelReceiver* self)
{
    return (unlink(self->Address.sun_path) == 0) || (errno == ENOENT);
}

static inline void PosixChannelReceiver_ReportCreateFailure(enum SolidSyslogChannelErrors code)
{
    SolidSyslog_ErrorWithNativeCode(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogPosixChannelReceiverErrorSource,
        SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED,
        (int32_t) code,
        (int32_t) errno
    );
}

static void PosixChannelReceiver_Close(struct SolidSyslogPosixChannelReceiver* self)
{
    (void) close(self->Fd);
    self->Fd = SOLIDSYSLOG_POSIX_CHANNEL_RECEIVER_NO_SOCKET;
    if (self->IsBound)
    {
        (void) PosixChannelReceiver_RemoveFile(self);
        self->IsBound = false;
    }
}

void SolidSyslogPosixChannelReceiver_Cleanup(struct SolidSyslogPosixChannelReceiver* self)
{
    PosixChannelReceiver_Close(self);
    self->Logger = NULL;
}

/* The datagram is read onto the calling task's stack, and the request's
 * texts point into it until SolidSyslog_LogRequest returns. */
bool SolidSyslogPosixChannelReceiver_Service(struct SolidSyslogPosixChannelReceiver* receiver)
{
    bool taken = false;

    if (PosixChannelReceiver_HasSocket(receiver))
    {
        uint8_t datagram[SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES];
        ssize_t received = recv(receiver->Fd, datagram, sizeof(datagram), MSG_DONTWAIT);

        taken = (received >= 0);
        if (taken)
        {
            struct SolidSyslogRequest request;

            SolidSyslogPosixChannelWire_Decode(datagram, &request);
            SolidSyslog_LogRequest(receiver->Logger, &request);
        }
    }

    return taken;
}

static inline bool PosixChannelReceiver_HasSocket(const struct SolidSyslogPosixChannelReceiver* receiver)
{
    return (receiver != NULL) && (receiver->Fd >= 0);
}
