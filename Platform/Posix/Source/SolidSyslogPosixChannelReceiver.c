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
#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"

const struct SolidSyslogErrorSource SolidSyslogPosixChannelReceiverErrorSource = {
    "PosixChannelReceiver",
    SolidSyslogChannelErrors_Name
};

static inline bool PosixChannelReceiver_HasSocket(const struct SolidSyslogPosixChannelReceiver* receiver);
static bool PosixChannelReceiver_BindWithMode(struct SolidSyslogPosixChannelReceiver* self, mode_t mode);
static inline bool PosixChannelReceiver_RemoveFile(const struct SolidSyslogPosixChannelReceiver* self);
static void PosixChannelReceiver_NoteItsFile(struct SolidSyslogPosixChannelReceiver* self);
static inline void PosixChannelReceiver_ReportCreateFailure(enum SolidSyslogChannelErrors code);
static void PosixChannelReceiver_Close(struct SolidSyslogPosixChannelReceiver* self);
static bool PosixChannelReceiver_FileIsStillItsOwn(const struct SolidSyslogPosixChannelReceiver* self);
static void PosixChannelReceiver_LogDatagram(
    struct SolidSyslogPosixChannelReceiver* self,
    const uint8_t* datagram,
    size_t length
);
static void PosixChannelReceiver_ReportLost(uint32_t lost);
static void PosixChannelReceiver_NoteNothingTaken(struct SolidSyslogPosixChannelReceiver* self, int receiveErrno);
static inline bool PosixChannelReceiver_IsAFault(int receiveErrno);

bool SolidSyslogPosixChannelReceiver_Initialise(
    struct SolidSyslogPosixChannelReceiver* self,
    const struct SolidSyslogPosixChannelReceiverConfig* config
)
{
    self->Logger = config->Logger;
    (void) memset(&self->Address, 0, sizeof(self->Address));
    self->Address.sun_family = AF_UNIX;
    (void) memcpy(self->Address.sun_path, config->SocketPath, strlen(config->SocketPath));
    self->KnowsItsFile = false;
    self->IsRefusingRequests = false;
    self->IsFailingToReceive = false;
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
static inline bool PosixChannelReceiver_HasSocket(const struct SolidSyslogPosixChannelReceiver* receiver)
{
    return (receiver != NULL) && (receiver->Fd >= 0);
}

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
        PosixChannelReceiver_NoteItsFile(self);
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
    int status = unlink(self->Address.sun_path);
    int unlinkErrno = (status != 0) ? errno : 0;

    return (status == 0) || (unlinkErrno == ENOENT);
}

static void PosixChannelReceiver_NoteItsFile(struct SolidSyslogPosixChannelReceiver* self)
{
    struct stat own;

    self->KnowsItsFile = (lstat(self->Address.sun_path, &own) == 0);
    if (self->KnowsItsFile)
    {
        self->FileDevice = own.st_dev;
        self->FileInode = own.st_ino;
    }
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
    if (PosixChannelReceiver_FileIsStillItsOwn(self))
    {
        (void) PosixChannelReceiver_RemoveFile(self);
    }
    self->KnowsItsFile = false;
}

/* Another receiver may have taken the path since, and its file is not this
 * one's to remove. */
static bool PosixChannelReceiver_FileIsStillItsOwn(const struct SolidSyslogPosixChannelReceiver* self)
{
    struct stat found;
    bool own = false;

    if (self->KnowsItsFile && (lstat(self->Address.sun_path, &found) == 0))
    {
        own = (found.st_dev == self->FileDevice) && (found.st_ino == self->FileInode);
    }

    return own;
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
            receiver->IsFailingToReceive = false;
            PosixChannelReceiver_LogDatagram(receiver, datagram, (size_t) received);
        }
        else
        {
            PosixChannelReceiver_NoteNothingTaken(receiver, errno);
        }
    }

    return taken;
}

/* A caller is not trusted, so a run of datagrams that are not requests is
 * reported once, and again only after one that is. */
static void PosixChannelReceiver_LogDatagram(
    struct SolidSyslogPosixChannelReceiver* self,
    const uint8_t* datagram,
    size_t length
)
{
    struct SolidSyslogRequest request;
    uint32_t lost = 0U;
    enum SolidSyslogChannelErrors fault = SOLIDSYSLOG_CHANNEL_ERROR_MAX;

    if (SolidSyslogPosixChannelWire_Decode(datagram, length, &request, &lost, &fault))
    {
        self->IsRefusingRequests = false;
        PosixChannelReceiver_ReportLost(lost);
        SolidSyslog_LogRequest(self->Logger, &request);
    }
    else if (!self->IsRefusingRequests)
    {
        self->IsRefusingRequests = true;
        PosixChannelReceiver_Report(SOLIDSYSLOG_SEVERITY_WARNING, SOLIDSYSLOG_CAT_CHANNEL_REQUEST_REFUSED, fault);
    }
    else
    {
        /* Later in a run already reported. */
    }
}

/* The count is the caller's, and comes once with the request that follows
 * its losses, so each is reported as it arrives. */
static void PosixChannelReceiver_ReportLost(uint32_t lost)
{
    if (lost > 0U)
    {
        SolidSyslog_ErrorWithNativeCode(
            SOLIDSYSLOG_SEVERITY_WARNING,
            &SolidSyslogPosixChannelReceiverErrorSource,
            SOLIDSYSLOG_CAT_CHANNEL_REQUESTS_LOST,
            (int32_t) SOLIDSYSLOG_CHANNEL_ERROR_REQUESTS_NOT_SENT,
            (lost > (uint32_t) INT32_MAX) ? INT32_MAX : (int32_t) lost
        );
    }
}

/* Nothing waiting is the ordinary answer; anything else is a fault, reported
 * once per run of them. */
static void PosixChannelReceiver_NoteNothingTaken(struct SolidSyslogPosixChannelReceiver* self, int receiveErrno)
{
    if (PosixChannelReceiver_IsAFault(receiveErrno) && !self->IsFailingToReceive)
    {
        self->IsFailingToReceive = true;
        SolidSyslog_ErrorWithNativeCode(
            SOLIDSYSLOG_SEVERITY_ERROR,
            &SolidSyslogPosixChannelReceiverErrorSource,
            SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED,
            (int32_t) SOLIDSYSLOG_CHANNEL_ERROR_RECEIVE_FAILED,
            (int32_t) receiveErrno
        );
    }
}

static inline bool PosixChannelReceiver_IsAFault(int receiveErrno)
{
    return (receiveErrno != EAGAIN) && (receiveErrno != EINTR);
}
