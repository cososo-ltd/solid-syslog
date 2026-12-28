/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixDatagram.h"

#include <errno.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "SolidSyslogDatagram.h"
#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogPosixAddressPrivate.h"
#include "SolidSyslogPosixDatagramErrors.h"
#include "SolidSyslogPosixDatagramPrivate.h"
#include "SolidSyslogUdpPayload.h"

const struct SolidSyslogErrorSource SolidSyslogPosixDatagramErrorSource = {
    "PosixDatagram",
    SolidSyslogDatagramErrors_Name
};

struct SolidSyslogAddress;

enum
{
    INVALID_FD = -1
};

static bool PosixDatagram_Open(struct SolidSyslogDatagram* base);
static enum SolidSyslogDatagramSendResult PosixDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
);
static size_t PosixDatagram_MaxPayload(struct SolidSyslogDatagram* base);
static void PosixDatagram_Close(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogPosixDatagram* PosixDatagram_SelfFromBase(struct SolidSyslogDatagram* base);
static inline bool PosixDatagram_ConnectIfNeeded(
    struct SolidSyslogPosixDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool PosixDatagram_IsFileDescriptorValid(int fd);

void SolidSyslogPosixDatagram_Initialise(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogPosixDatagram* self = PosixDatagram_SelfFromBase(base);
    self->Base.Open = PosixDatagram_Open;
    self->Base.SendTo = PosixDatagram_SendTo;
    self->Base.MaxPayload = PosixDatagram_MaxPayload;
    self->Base.Close = PosixDatagram_Close;
    self->Fd = INVALID_FD;
    self->Connected = false;
}

static inline struct SolidSyslogPosixDatagram* PosixDatagram_SelfFromBase(struct SolidSyslogDatagram* base)
{
    return (struct SolidSyslogPosixDatagram*) base;
}

void SolidSyslogPosixDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    PosixDatagram_Close(base);
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

static inline bool PosixDatagram_IsFileDescriptorValid(int fd)
{
    return fd >= 0;
}

static bool PosixDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogPosixDatagram* self = PosixDatagram_SelfFromBase(base);
    bool opened = false;
    if (PosixDatagram_IsFileDescriptorValid(self->Fd))
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        PosixDatagram_Report(
            SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_ARGUMENT,
            SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
        );
    }
    else
    {
        self->Fd = socket(AF_INET, SOCK_DGRAM, 0);
        opened = PosixDatagram_IsFileDescriptorValid(self->Fd);
    }
    return opened;
}

static enum SolidSyslogDatagramSendResult PosixDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
)
{
    struct SolidSyslogPosixDatagram* self = PosixDatagram_SelfFromBase(base);
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    if (PosixDatagram_ConnectIfNeeded(self, addr))
    {
        ssize_t sent = sendto(
            self->Fd,
            buffer,
            size,
            0,
            SolidSyslogPosixAddress_AsConstSockaddr(addr),
            (socklen_t) sizeof(struct sockaddr_in)
        );
        /* Capture errno immediately after sendto so the EMSGSIZE test below
         * satisfies MISRA 22.10 - no intervening C-library calls between
         * the errno-setting function and the read. */
        int sendErrno = (sent < 0) ? errno : 0;
        if (sent >= 0)
        {
            result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT;
        }
        else if (sendErrno == EMSGSIZE)
        {
            result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE;
        }
        else
        {
            /* generic send failure - result stays Failed */
        }
    }
    return result;
}

static inline bool PosixDatagram_ConnectIfNeeded(
    struct SolidSyslogPosixDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (!self->Connected)
    {
        int connected =
            connect(self->Fd, SolidSyslogPosixAddress_AsConstSockaddr(addr), (socklen_t) sizeof(struct sockaddr_in));
        if (connected == 0)
        {
            const int pmtu = IP_PMTUDISC_DO;
            (void) setsockopt(self->Fd, IPPROTO_IP, IP_MTU_DISCOVER, &pmtu, sizeof(pmtu));
            self->Connected = true;
        }
    }
    return self->Connected;
}

static size_t PosixDatagram_MaxPayload(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogPosixDatagram* self = PosixDatagram_SelfFromBase(base);
    size_t result = SolidSyslogUdpPayload_UnknownPath(false);
    if (self->Connected)
    {
        int mtu = 0;
        socklen_t optlen = sizeof(mtu);
        if ((getsockopt(self->Fd, IPPROTO_IP, IP_MTU, &mtu, &optlen) == 0) && (mtu > 0))
        {
            result = SolidSyslogUdpPayload_FromMtu((size_t) mtu, false);
        }
    }
    return result;
}

static void PosixDatagram_Close(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogPosixDatagram* self = PosixDatagram_SelfFromBase(base);
    if (PosixDatagram_IsFileDescriptorValid(self->Fd))
    {
        close(self->Fd);
        self->Fd = INVALID_FD;
        self->Connected = false;
    }
}
