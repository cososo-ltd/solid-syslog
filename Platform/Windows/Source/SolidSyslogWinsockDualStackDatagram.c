/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogWinsockDualStackDatagram.h"

#include <stdbool.h>
#include <stddef.h>
#include <ws2tcpip.h>

#include "SolidSyslogDatagram.h"
#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogUdpPayload.h"
#include "SolidSyslogWinsockAddressPrivate.h"
#include "SolidSyslogWinsockDualStackDatagramErrors.h"
#include "SolidSyslogWinsockDualStackDatagramInternal.h"
#include "SolidSyslogWinsockDualStackDatagramPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogWinsockDualStackDatagramErrorSource = {
    "WinsockDualStackDatagram",
    SolidSyslogDatagramErrors_Name
};

/* File-local forwarders. Taking the address of a __declspec(dllimport)
   Winsock function for static initialisation triggers MSVC C4232 (the address
   isn't a compile-time constant); forwarding through a static function whose
   address IS a compile-time constant avoids the warning without a suppression. */
static SOCKET WSAAPI WinsockDualStackDatagram_CallSocket(int af, int type, int protocol);
static int WSAAPI WinsockDualStackDatagram_CallSendTo(
    SOCKET s,
    const char* buf,
    int len,
    int flags,
    const struct sockaddr* to,
    int tolen
);
static int WSAAPI WinsockDualStackDatagram_CallCloseSocket(SOCKET s);
static int WSAAPI WinsockDualStackDatagram_CallConnect(SOCKET s, const struct sockaddr* name, int namelen);
static int WSAAPI
WinsockDualStackDatagram_CallSetSockOpt(SOCKET s, int level, int optname, const char* optval, int optlen);
static int WSAAPI WinsockDualStackDatagram_CallGetSockOpt(SOCKET s, int level, int optname, char* optval, int* optlen);

WinsockDualStackDatagramSocketFn WinsockDualStackDatagram_socket = WinsockDualStackDatagram_CallSocket;
WinsockDualStackDatagramSendToFn WinsockDualStackDatagram_sendto = WinsockDualStackDatagram_CallSendTo;
WinsockDualStackDatagramCloseSocketFn WinsockDualStackDatagram_closesocket = WinsockDualStackDatagram_CallCloseSocket;
WinsockDualStackDatagramConnectFn WinsockDualStackDatagram_connect = WinsockDualStackDatagram_CallConnect;
WinsockDualStackDatagramSetSockOptFn WinsockDualStackDatagram_setsockopt = WinsockDualStackDatagram_CallSetSockOpt;
WinsockDualStackDatagramGetSockOptFn WinsockDualStackDatagram_getsockopt = WinsockDualStackDatagram_CallGetSockOpt;

static SOCKET WSAAPI WinsockDualStackDatagram_CallSocket(int af, int type, int protocol)
{
    return socket(af, type, protocol);
}

static int WSAAPI
WinsockDualStackDatagram_CallSendTo(SOCKET s, const char* buf, int len, int flags, const struct sockaddr* to, int tolen)
{
    return sendto(s, buf, len, flags, to, tolen);
}

static int WSAAPI WinsockDualStackDatagram_CallCloseSocket(SOCKET s)
{
    return closesocket(s);
}

static int WSAAPI WinsockDualStackDatagram_CallConnect(SOCKET s, const struct sockaddr* name, int namelen)
{
    return connect(s, name, namelen);
}

static int WSAAPI
WinsockDualStackDatagram_CallSetSockOpt(SOCKET s, int level, int optname, const char* optval, int optlen)
{
    return setsockopt(s, level, optname, optval, optlen);
}

static int WSAAPI WinsockDualStackDatagram_CallGetSockOpt(SOCKET s, int level, int optname, char* optval, int* optlen)
{
    return getsockopt(s, level, optname, optval, optlen);
}

static bool WinsockDualStackDatagram_Open(struct SolidSyslogDatagram* base);
static enum SolidSyslogDatagramSendResult WinsockDualStackDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
);
static size_t WinsockDualStackDatagram_MaxPayload(struct SolidSyslogDatagram* base);
static void WinsockDualStackDatagram_Close(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogWinsockDualStackDatagram* WinsockDualStackDatagram_SelfFromBase(
    struct SolidSyslogDatagram* base
);
static inline bool WinsockDualStackDatagram_ConnectIfNeeded(
    struct SolidSyslogWinsockDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool WinsockDualStackDatagram_TakeSocketIfNeeded(
    struct SolidSyslogWinsockDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool WinsockDualStackDatagram_IsSocketValid(SOCKET fd);
static inline void WinsockDualStackDatagram_EnablePathMtuDiscovery(
    const struct SolidSyslogWinsockDualStackDatagram* self
);

void SolidSyslogWinsockDualStackDatagram_Initialise(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogWinsockDualStackDatagram* self = WinsockDualStackDatagram_SelfFromBase(base);
    self->Base.Open = WinsockDualStackDatagram_Open;
    self->Base.SendTo = WinsockDualStackDatagram_SendTo;
    self->Base.MaxPayload = WinsockDualStackDatagram_MaxPayload;
    self->Base.Close = WinsockDualStackDatagram_Close;
    self->Fd = INVALID_SOCKET;
    self->IsOpen = false;
    self->Connected = false;
    self->IsIpv6 = false;
}

static inline struct SolidSyslogWinsockDualStackDatagram* WinsockDualStackDatagram_SelfFromBase(
    struct SolidSyslogDatagram* base
)
{
    return (struct SolidSyslogWinsockDualStackDatagram*) base;
}

void SolidSyslogWinsockDualStackDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    WinsockDualStackDatagram_Close(base);
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

/* No socket is taken here. The sender opens its datagram before it resolves
 * its destination, so the family the socket must be is not yet known. */
static bool WinsockDualStackDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogWinsockDualStackDatagram* self = WinsockDualStackDatagram_SelfFromBase(base);
    bool opened = false;
    if (self->IsOpen)
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        WinsockDualStackDatagram_Report(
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

static enum SolidSyslogDatagramSendResult WinsockDualStackDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
)
{
    struct SolidSyslogWinsockDualStackDatagram* self = WinsockDualStackDatagram_SelfFromBase(base);
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    if (WinsockDualStackDatagram_ConnectIfNeeded(self, addr))
    {
        int sent = WinsockDualStackDatagram_sendto(
            self->Fd,
            (const char*) buffer,
            (int) size,
            0,
            SolidSyslogWinsockAddress_AsConstSockaddr(addr),
            SolidSyslogWinsockAddress_Length(addr)
        );
        if (sent != SOCKET_ERROR)
        {
            result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT;
        }
        else if (WSAGetLastError() == WSAEMSGSIZE)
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

static inline bool WinsockDualStackDatagram_ConnectIfNeeded(
    struct SolidSyslogWinsockDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (!self->Connected && WinsockDualStackDatagram_TakeSocketIfNeeded(self, addr))
    {
        int connected = WinsockDualStackDatagram_connect(
            self->Fd,
            SolidSyslogWinsockAddress_AsConstSockaddr(addr),
            SolidSyslogWinsockAddress_Length(addr)
        );
        if (connected != SOCKET_ERROR)
        {
            WinsockDualStackDatagram_EnablePathMtuDiscovery(self);
            self->Connected = true;
        }
    }
    return self->Connected;
}

/* The first SendTo is the first call to see the destination, and so its
 * family. A socket that could not be taken is tried for again on the next. */
static inline bool WinsockDualStackDatagram_TakeSocketIfNeeded(
    struct SolidSyslogWinsockDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (self->IsOpen && !WinsockDualStackDatagram_IsSocketValid(self->Fd))
    {
        self->IsIpv6 = SolidSyslogWinsockAddress_IsIpv6(addr);
        self->Fd = WinsockDualStackDatagram_socket(SolidSyslogWinsockAddress_Family(addr), SOCK_DGRAM, 0);
    }
    return WinsockDualStackDatagram_IsSocketValid(self->Fd);
}

static inline bool WinsockDualStackDatagram_IsSocketValid(SOCKET fd)
{
    return fd != INVALID_SOCKET;
}

/* One value turns discovery on for either family; the level and the option
 * are what differ. */
static inline void WinsockDualStackDatagram_EnablePathMtuDiscovery(
    const struct SolidSyslogWinsockDualStackDatagram* self
)
{
    const int pmtu = IP_PMTUDISC_DO;
    int level = self->IsIpv6 ? IPPROTO_IPV6 : IPPROTO_IP;
    int option = self->IsIpv6 ? IPV6_MTU_DISCOVER : IP_MTU_DISCOVER;
    (void) WinsockDualStackDatagram_setsockopt(self->Fd, level, option, (const char*) &pmtu, (int) sizeof(pmtu));
}

static size_t WinsockDualStackDatagram_MaxPayload(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogWinsockDualStackDatagram* self = WinsockDualStackDatagram_SelfFromBase(base);
    size_t result = SolidSyslogUdpPayload_UnknownPath(self->IsIpv6);
    if (self->Connected)
    {
        int mtu = 0;
        int optlen = (int) sizeof(mtu);
        int level = self->IsIpv6 ? IPPROTO_IPV6 : IPPROTO_IP;
        int option = self->IsIpv6 ? IPV6_MTU : IP_MTU;
        int looked = WinsockDualStackDatagram_getsockopt(self->Fd, level, option, (char*) &mtu, &optlen);
        if ((looked != SOCKET_ERROR) && (mtu > 0))
        {
            result = SolidSyslogUdpPayload_FromMtu((size_t) mtu, self->IsIpv6);
        }
    }
    return result;
}

static void WinsockDualStackDatagram_Close(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogWinsockDualStackDatagram* self = WinsockDualStackDatagram_SelfFromBase(base);
    if (WinsockDualStackDatagram_IsSocketValid(self->Fd))
    {
        WinsockDualStackDatagram_closesocket(self->Fd);
        self->Fd = INVALID_SOCKET;
    }
    self->IsOpen = false;
    self->Connected = false;
    self->IsIpv6 = false;
}
