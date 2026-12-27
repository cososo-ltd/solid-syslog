/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixDualStackDatagram.h"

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
#include "SolidSyslogPosixDualStackDatagramErrors.h"
#include "SolidSyslogPosixDualStackDatagramPrivate.h"
#include "SolidSyslogUdpPayload.h"

const struct SolidSyslogErrorSource SolidSyslogPosixDualStackDatagramErrorSource = {
    "PosixDualStackDatagram",
    SolidSyslogDatagramErrors_Name
};

struct SolidSyslogAddress;

enum
{
    INVALID_FD = -1
};

static bool PosixDualStackDatagram_Open(struct SolidSyslogDatagram* base);
static enum SolidSyslogDatagramSendResult PosixDualStackDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
);
static size_t PosixDualStackDatagram_MaxPayload(struct SolidSyslogDatagram* base);
static void PosixDualStackDatagram_Close(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogPosixDualStackDatagram* PosixDualStackDatagram_SelfFromBase(
    struct SolidSyslogDatagram* base
);
static inline bool PosixDualStackDatagram_ConnectIfNeeded(
    struct SolidSyslogPosixDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool PosixDualStackDatagram_TakeSocketIfNeeded(
    struct SolidSyslogPosixDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool PosixDualStackDatagram_IsFileDescriptorValid(int fd);
static inline void PosixDualStackDatagram_EnablePathMtuDiscovery(const struct SolidSyslogPosixDualStackDatagram* self);

void SolidSyslogPosixDualStackDatagram_Initialise(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogPosixDualStackDatagram* self = PosixDualStackDatagram_SelfFromBase(base);
    self->Base.Open = PosixDualStackDatagram_Open;
    self->Base.SendTo = PosixDualStackDatagram_SendTo;
    self->Base.MaxPayload = PosixDualStackDatagram_MaxPayload;
    self->Base.Close = PosixDualStackDatagram_Close;
    self->Fd = INVALID_FD;
    self->IsOpen = false;
    self->Connected = false;
    self->IsIpv6 = false;
}

static inline struct SolidSyslogPosixDualStackDatagram* PosixDualStackDatagram_SelfFromBase(
    struct SolidSyslogDatagram* base
)
{
    return (struct SolidSyslogPosixDualStackDatagram*) base;
}

void SolidSyslogPosixDualStackDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    PosixDualStackDatagram_Close(base);
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

/* No socket is taken here. The sender opens its datagram before it resolves
 * its destination, so the family the socket must be is not yet known. */
static bool PosixDualStackDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogPosixDualStackDatagram* self = PosixDualStackDatagram_SelfFromBase(base);
    bool opened = false;
    if (self->IsOpen)
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        PosixDualStackDatagram_Report(
            SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_ARGUMENT,
            SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
        );
    }
    else
    {
        self->IsOpen = true;
        opened = true;
    }
    return opened;
}

static enum SolidSyslogDatagramSendResult PosixDualStackDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
)
{
    struct SolidSyslogPosixDualStackDatagram* self = PosixDualStackDatagram_SelfFromBase(base);
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    if (PosixDualStackDatagram_ConnectIfNeeded(self, addr))
    {
        ssize_t sent = sendto(
            self->Fd,
            buffer,
            size,
            0,
            SolidSyslogPosixAddress_AsConstSockaddr(addr),
            SolidSyslogPosixAddress_Length(addr)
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

static inline bool PosixDualStackDatagram_ConnectIfNeeded(
    struct SolidSyslogPosixDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (!self->Connected && PosixDualStackDatagram_TakeSocketIfNeeded(self, addr))
    {
        int connected = connect(
            self->Fd,
            SolidSyslogPosixAddress_AsConstSockaddr(addr),
            SolidSyslogPosixAddress_Length(addr)
        );
        if (connected == 0)
        {
            PosixDualStackDatagram_EnablePathMtuDiscovery(self);
            self->Connected = true;
        }
    }
    return self->Connected;
}

/* The first SendTo is the first call to see the destination, and so its
 * family. A socket that could not be taken is tried for again on the next. */
static inline bool PosixDualStackDatagram_TakeSocketIfNeeded(
    struct SolidSyslogPosixDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (self->IsOpen && !PosixDualStackDatagram_IsFileDescriptorValid(self->Fd))
    {
        self->IsIpv6 = SolidSyslogPosixAddress_IsIpv6(addr);
        self->Fd = socket(SolidSyslogPosixAddress_Family(addr), SOCK_DGRAM, 0);
    }
    return PosixDualStackDatagram_IsFileDescriptorValid(self->Fd);
}

static inline bool PosixDualStackDatagram_IsFileDescriptorValid(int fd)
{
    return fd >= 0;
}

static inline void PosixDualStackDatagram_EnablePathMtuDiscovery(const struct SolidSyslogPosixDualStackDatagram* self)
{
    if (self->IsIpv6)
    {
        const int pmtu = IPV6_PMTUDISC_DO;
        (void) setsockopt(self->Fd, IPPROTO_IPV6, IPV6_MTU_DISCOVER, &pmtu, sizeof(pmtu));
    }
    else
    {
        const int pmtu = IP_PMTUDISC_DO;
        (void) setsockopt(self->Fd, IPPROTO_IP, IP_MTU_DISCOVER, &pmtu, sizeof(pmtu));
    }
}

static size_t PosixDualStackDatagram_MaxPayload(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogPosixDualStackDatagram* self = PosixDualStackDatagram_SelfFromBase(base);
    size_t result = SolidSyslogUdpPayload_UnknownPath(self->IsIpv6);
    if (self->Connected)
    {
        int mtu = 0;
        socklen_t optlen = sizeof(mtu);
        int level = self->IsIpv6 ? IPPROTO_IPV6 : IPPROTO_IP;
        int option = self->IsIpv6 ? IPV6_MTU : IP_MTU;
        if ((getsockopt(self->Fd, level, option, &mtu, &optlen) == 0) && (mtu > 0))
        {
            result = SolidSyslogUdpPayload_FromMtu((size_t) mtu, self->IsIpv6);
        }
    }
    return result;
}

static void PosixDualStackDatagram_Close(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogPosixDualStackDatagram* self = PosixDualStackDatagram_SelfFromBase(base);
    if (PosixDualStackDatagram_IsFileDescriptorValid(self->Fd))
    {
        close(self->Fd);
        self->Fd = INVALID_FD;
    }
    self->IsOpen = false;
    self->Connected = false;
    self->IsIpv6 = false;
}
