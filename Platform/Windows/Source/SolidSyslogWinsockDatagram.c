/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogWinsockDatagram.h"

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
#include "SolidSyslogWinsockDatagramErrors.h"
#include "SolidSyslogWinsockDatagramInternal.h"
#include "SolidSyslogWinsockDatagramPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogWinsockDatagramErrorSource = {
    "WinsockDatagram",
    SolidSyslogDatagramErrors_Name
};

/* File-local forwarders. Taking the address of a __declspec(dllimport)
   Winsock function for static initialisation triggers MSVC C4232 (the address
   isn't a compile-time constant); forwarding through a static function whose
   address IS a compile-time constant avoids the warning without a suppression. */
static SOCKET WSAAPI WinsockDatagram_CallSocket(int af, int type, int protocol);
static int WSAAPI
WinsockDatagram_CallSendTo(SOCKET s, const char* buf, int len, int flags, const struct sockaddr* to, int tolen);
static int WSAAPI WinsockDatagram_CallCloseSocket(SOCKET s);
static int WSAAPI WinsockDatagram_CallConnect(SOCKET s, const struct sockaddr* name, int namelen);
static int WSAAPI WinsockDatagram_CallSetSockOpt(SOCKET s, int level, int optname, const char* optval, int optlen);
static int WSAAPI WinsockDatagram_CallGetSockOpt(SOCKET s, int level, int optname, char* optval, int* optlen);

WinsockSocketFn Winsock_socket = WinsockDatagram_CallSocket;
WinsockSendToFn Winsock_sendto = WinsockDatagram_CallSendTo;
WinsockCloseSocketFn Winsock_closesocket = WinsockDatagram_CallCloseSocket;
WinsockConnectFn Winsock_connect = WinsockDatagram_CallConnect;
WinsockSetSockOptFn Winsock_setsockopt = WinsockDatagram_CallSetSockOpt;
WinsockGetSockOptFn Winsock_getsockopt = WinsockDatagram_CallGetSockOpt;

static SOCKET WSAAPI WinsockDatagram_CallSocket(int af, int type, int protocol)
{
    return socket(af, type, protocol);
}

static int WSAAPI
WinsockDatagram_CallSendTo(SOCKET s, const char* buf, int len, int flags, const struct sockaddr* to, int tolen)
{
    return sendto(s, buf, len, flags, to, tolen);
}

static int WSAAPI WinsockDatagram_CallCloseSocket(SOCKET s)
{
    return closesocket(s);
}

static int WSAAPI WinsockDatagram_CallConnect(SOCKET s, const struct sockaddr* name, int namelen)
{
    return connect(s, name, namelen);
}

static int WSAAPI WinsockDatagram_CallSetSockOpt(SOCKET s, int level, int optname, const char* optval, int optlen)
{
    return setsockopt(s, level, optname, optval, optlen);
}

static int WSAAPI WinsockDatagram_CallGetSockOpt(SOCKET s, int level, int optname, char* optval, int* optlen)
{
    return getsockopt(s, level, optname, optval, optlen);
}

static bool WinsockDatagram_Open(struct SolidSyslogDatagram* base);
static enum SolidSyslogDatagramSendResult WinsockDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
);
static size_t WinsockDatagram_MaxPayload(struct SolidSyslogDatagram* base);
static void WinsockDatagram_Close(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogWinsockDatagram* WinsockDatagram_SelfFromBase(struct SolidSyslogDatagram* base);
static inline bool WinsockDatagram_ConnectIfNeeded(
    struct SolidSyslogWinsockDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool WinsockDatagram_TakeSocketIfNeeded(
    struct SolidSyslogWinsockDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool WinsockDatagram_IsSocketValid(SOCKET fd);
static inline void WinsockDatagram_EnablePathMtuDiscovery(const struct SolidSyslogWinsockDatagram* self);

void SolidSyslogWinsockDatagram_Initialise(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogWinsockDatagram* self = WinsockDatagram_SelfFromBase(base);
    self->Base.Open = WinsockDatagram_Open;
    self->Base.SendTo = WinsockDatagram_SendTo;
    self->Base.MaxPayload = WinsockDatagram_MaxPayload;
    self->Base.Close = WinsockDatagram_Close;
    self->Fd = INVALID_SOCKET;
    self->IsOpen = false;
    self->Connected = false;
    self->IsIpv6 = false;
}

static inline struct SolidSyslogWinsockDatagram* WinsockDatagram_SelfFromBase(struct SolidSyslogDatagram* base)
{
    return (struct SolidSyslogWinsockDatagram*) base;
}

void SolidSyslogWinsockDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    WinsockDatagram_Close(base);
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

/* No socket is taken here. The sender opens its datagram before it resolves
 * its destination, so the family the socket must be is not yet known. */
static bool WinsockDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogWinsockDatagram* self = WinsockDatagram_SelfFromBase(base);
    bool opened = false;
    if (self->IsOpen)
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        WinsockDatagram_Report(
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

static enum SolidSyslogDatagramSendResult WinsockDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
)
{
    struct SolidSyslogWinsockDatagram* self = WinsockDatagram_SelfFromBase(base);
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    if (WinsockDatagram_ConnectIfNeeded(self, addr))
    {
        int sent = Winsock_sendto(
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

static inline bool WinsockDatagram_ConnectIfNeeded(
    struct SolidSyslogWinsockDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (!self->Connected && WinsockDatagram_TakeSocketIfNeeded(self, addr))
    {
        int connected = Winsock_connect(
            self->Fd,
            SolidSyslogWinsockAddress_AsConstSockaddr(addr),
            SolidSyslogWinsockAddress_Length(addr)
        );
        if (connected != SOCKET_ERROR)
        {
            WinsockDatagram_EnablePathMtuDiscovery(self);
            self->Connected = true;
        }
    }
    return self->Connected;
}

/* The first SendTo is the first call to see the destination, and so its
 * family. A socket that could not be taken is tried for again on the next. */
static inline bool WinsockDatagram_TakeSocketIfNeeded(
    struct SolidSyslogWinsockDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (self->IsOpen && !WinsockDatagram_IsSocketValid(self->Fd))
    {
        self->IsIpv6 = SolidSyslogWinsockAddress_IsIpv6(addr);
        self->Fd = Winsock_socket(SolidSyslogWinsockAddress_Family(addr), SOCK_DGRAM, 0);
    }
    return WinsockDatagram_IsSocketValid(self->Fd);
}

static inline bool WinsockDatagram_IsSocketValid(SOCKET fd)
{
    return fd != INVALID_SOCKET;
}

/* One value turns discovery on for either family; the level and the option
 * are what differ. */
static inline void WinsockDatagram_EnablePathMtuDiscovery(const struct SolidSyslogWinsockDatagram* self)
{
    const int pmtu = IP_PMTUDISC_DO;
    int level = self->IsIpv6 ? IPPROTO_IPV6 : IPPROTO_IP;
    int option = self->IsIpv6 ? IPV6_MTU_DISCOVER : IP_MTU_DISCOVER;
    (void) Winsock_setsockopt(self->Fd, level, option, (const char*) &pmtu, (int) sizeof(pmtu));
}

static size_t WinsockDatagram_MaxPayload(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogWinsockDatagram* self = WinsockDatagram_SelfFromBase(base);
    /* Zero until connected: with no path there is no limit to report. */
    size_t result = 0U;
    if (self->Connected)
    {
        int mtu = 0;
        int optlen = (int) sizeof(mtu);
        int level = self->IsIpv6 ? IPPROTO_IPV6 : IPPROTO_IP;
        int option = self->IsIpv6 ? IPV6_MTU : IP_MTU;
        int looked = Winsock_getsockopt(self->Fd, level, option, (char*) &mtu, &optlen);
        result = SolidSyslogUdpPayload_UnknownPath(self->IsIpv6);
        if ((looked != SOCKET_ERROR) && (mtu > 0))
        {
            result = SolidSyslogUdpPayload_FromMtu((size_t) mtu, self->IsIpv6);
        }
    }
    return result;
}

static void WinsockDatagram_Close(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogWinsockDatagram* self = WinsockDatagram_SelfFromBase(base);
    if (WinsockDatagram_IsSocketValid(self->Fd))
    {
        Winsock_closesocket(self->Fd);
        self->Fd = INVALID_SOCKET;
    }
    self->IsOpen = false;
    self->Connected = false;
    self->IsIpv6 = false;
}
