/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrDatagram.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogUdpPayload.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrDatagramErrors.h"
#include "SolidSyslogZephyrDatagramPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrDatagramErrorSource = {
    "ZephyrDatagram",
    SolidSyslogDatagramErrors_Name
};

struct SolidSyslogAddress;

enum
{
    ZEPHYR_DATAGRAM_NO_SOCKET = -1
};

static bool ZephyrDatagram_Open(struct SolidSyslogDatagram* base);
static enum SolidSyslogDatagramSendResult ZephyrDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
);
static size_t ZephyrDatagram_MaxPayload(struct SolidSyslogDatagram* base);
static void ZephyrDatagram_Close(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogZephyrDatagram* ZephyrDatagram_SelfFromBase(struct SolidSyslogDatagram* base);
static inline bool ZephyrDatagram_TakeSocketIfNeeded(
    struct SolidSyslogZephyrDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool ZephyrDatagram_IsSocketValid(int fd);
static inline void ZephyrDatagram_ConnectIfNeeded(
    struct SolidSyslogZephyrDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool ZephyrDatagram_IsRefusedForSize(int sendErrno);
static inline size_t ZephyrDatagram_Ipv4Limit(const struct SolidSyslogZephyrDatagram* self);
static inline size_t ZephyrDatagram_StatedLimit(const struct SolidSyslogZephyrDatagram* self);
static inline size_t ZephyrDatagram_StackLimit(const struct SolidSyslogZephyrDatagram* self);
static inline bool ZephyrDatagram_MayFallBack(const struct SolidSyslogZephyrDatagram* self);
static inline size_t ZephyrDatagram_Ipv6Limit(const struct SolidSyslogZephyrDatagram* self);

void SolidSyslogZephyrDatagram_Initialise(
    struct SolidSyslogDatagram* base,
    const struct SolidSyslogZephyrDatagramConfig* config
)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    self->Config.GetPayloadLimit = NULL;
    self->Config.PayloadLimitContext = NULL;
    if (config != NULL)
    {
        self->Config = *config;
    }
    self->Base.Open = ZephyrDatagram_Open;
    self->Base.SendTo = ZephyrDatagram_SendTo;
    self->Base.MaxPayload = ZephyrDatagram_MaxPayload;
    self->Base.Close = ZephyrDatagram_Close;
    self->Fd = ZEPHYR_DATAGRAM_NO_SOCKET;
    self->IsOpen = false;
    self->Connected = false;
    self->IsIpv6 = false;
    self->LastSendRefusedForSize = false;
}

static inline struct SolidSyslogZephyrDatagram* ZephyrDatagram_SelfFromBase(struct SolidSyslogDatagram* base)
{
    return (struct SolidSyslogZephyrDatagram*) base;
}

void SolidSyslogZephyrDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    ZephyrDatagram_Close(base);
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

/* No socket is taken here. The sender opens its datagram before it resolves
 * its destination, so the family the socket must be is not yet known. */
static bool ZephyrDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    bool opened = false;
    if (self->IsOpen)
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        ZephyrDatagram_Report(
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

static enum SolidSyslogDatagramSendResult ZephyrDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    if (ZephyrDatagram_TakeSocketIfNeeded(self, addr))
    {
        ZephyrDatagram_ConnectIfNeeded(self, addr);
        ssize_t sent = zsock_sendto(
            self->Fd,
            buffer,
            size,
            ZSOCK_MSG_DONTWAIT,
            SolidSyslogZephyrAddress_AsConstSockaddr(addr),
            SolidSyslogZephyrAddress_Length(addr)
        );
        /* Read at once: MISRA 22.10 allows no library call between the
         * function that sets errno and the test of it. */
        int sendErrno = (sent < 0) ? errno : 0;
        if (sent >= 0)
        {
            result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT;
        }
        else if (ZephyrDatagram_IsRefusedForSize(sendErrno))
        {
            result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE;
        }
        else
        {
            /* Any other refusal: the result stays FAILED. */
        }
    }
    self->LastSendRefusedForSize = (result == SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    return result;
}

/* The first SendTo is the first call to see the destination, and so its
 * family. A socket that could not be taken is tried for again on the next. */
static inline bool ZephyrDatagram_TakeSocketIfNeeded(
    struct SolidSyslogZephyrDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (self->IsOpen && !ZephyrDatagram_IsSocketValid(self->Fd))
    {
        self->IsIpv6 = SolidSyslogZephyrAddress_IsIpv6(addr);
        self->Fd = zsock_socket(SolidSyslogZephyrAddress_Family(addr), NET_SOCK_DGRAM, NET_IPPROTO_UDP);
    }
    return ZephyrDatagram_IsSocketValid(self->Fd);
}

static inline bool ZephyrDatagram_IsSocketValid(int fd)
{
    return fd >= 0;
}

static inline void ZephyrDatagram_ConnectIfNeeded(
    struct SolidSyslogZephyrDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (!self->Connected)
    {
        int rc = zsock_connect(
            self->Fd,
            SolidSyslogZephyrAddress_AsConstSockaddr(addr),
            SolidSyslogZephyrAddress_Length(addr)
        );
        self->Connected = (rc == 0);
    }
}

/* ENOMEM is the stack's answer for a datagram longer than the interface
 * carries; EMSGSIZE is the same on a socket set not to fragment. */
static inline bool ZephyrDatagram_IsRefusedForSize(int sendErrno)
{
    return (sendErrno == EMSGSIZE) || (sendErrno == ENOMEM);
}

static size_t ZephyrDatagram_MaxPayload(struct SolidSyslogDatagram* base)
{
    const struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    return self->IsIpv6 ? ZephyrDatagram_Ipv6Limit(self) : ZephyrDatagram_Ipv4Limit(self);
}

/* What the config states, else what the stack reports, else the tunable
 * where a fallback is due, else zero. */
static inline size_t ZephyrDatagram_Ipv4Limit(const struct SolidSyslogZephyrDatagram* self)
{
    size_t result = ZephyrDatagram_StatedLimit(self);
    if (result == 0U)
    {
        result = ZephyrDatagram_StackLimit(self);
    }
    if ((result == 0U) && ZephyrDatagram_MayFallBack(self))
    {
        result = SolidSyslogUdpPayload_Stated(NULL, NULL);
    }
    return result;
}

/* Zero where the config states no limit. */
static inline size_t ZephyrDatagram_StatedLimit(const struct SolidSyslogZephyrDatagram* self)
{
    size_t result = 0U;
    if (self->Config.GetPayloadLimit != NULL)
    {
        result = self->Config.GetPayloadLimit(self->Config.PayloadLimitContext);
    }
    return result;
}

/* Zero where the stack gives no answer. Each family has an option of its
 * own, and the stack answers only the one that matches the socket. */
static inline size_t ZephyrDatagram_StackLimit(const struct SolidSyslogZephyrDatagram* self)
{
    size_t result = 0U;
    if (self->Connected)
    {
        int mtu = 0;
        net_socklen_t mtuSize = (net_socklen_t) sizeof(mtu);
        int level = self->IsIpv6 ? NET_IPPROTO_IPV6 : NET_IPPROTO_IP;
        int option = self->IsIpv6 ? ZSOCK_IPV6_MTU : ZSOCK_IP_MTU;
        int rc = zsock_getsockopt(self->Fd, level, option, &mtu, &mtuSize);
        if ((rc == 0) && (mtu > 0))
        {
            result = SolidSyslogUdpPayload_FromMtu((size_t) mtu, self->IsIpv6);
        }
    }
    return result;
}

/* A fallback figure is for a connected socket the stack reports no MTU for,
 * and for a send the stack refused for size. Short of either, a failed send
 * says nothing of size, and zero leaves the record whole. */
static inline bool ZephyrDatagram_MayFallBack(const struct SolidSyslogZephyrDatagram* self)
{
    return self->Connected || self->LastSendRefusedForSize;
}

/* What the stack reports, else the size safe on any IPv6 path where a
 * fallback is due, else zero. The limit the config states is an IPv4 payload,
 * and is not applied to this family. */
static inline size_t ZephyrDatagram_Ipv6Limit(const struct SolidSyslogZephyrDatagram* self)
{
    size_t result = ZephyrDatagram_StackLimit(self);
    if ((result == 0U) && ZephyrDatagram_MayFallBack(self))
    {
        result = SolidSyslogUdpPayload_UnknownPath(true);
    }
    return result;
}

static void ZephyrDatagram_Close(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    if (ZephyrDatagram_IsSocketValid(self->Fd))
    {
        (void) zsock_close(self->Fd);
        self->Fd = ZEPHYR_DATAGRAM_NO_SOCKET;
    }
    self->IsOpen = false;
    self->Connected = false;
    self->IsIpv6 = false;
    self->LastSendRefusedForSize = false;
}
