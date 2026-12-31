#include "ZephyrSocketFake.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>

enum
{
    SOCKET_FAKE_NO_HINTS = -1,
    SOCKET_FAKE_MAX_RECORDED_LOOKUPS = 4,
    SOCKET_FAKE_DEFAULT_DESCRIPTOR = 3,
    SOCKET_FAKE_NO_DESCRIPTOR = -1,
    SOCKET_FAKE_PAYLOAD_CAPACITY = 2048,
    SOCKET_FAKE_OPTION_CAPACITY = 16,
    SOCKET_FAKE_ANSWER_CAPACITY = 4
};

/* An address a call was handed, read back as whichever family the test sent. */
union SocketFakeAddress
{
    struct net_sockaddr_in In;
    struct net_sockaddr_in6 In6;
};

static int socketFakeSocketResult = SOCKET_FAKE_DEFAULT_DESCRIPTOR;
static unsigned socketFakeSocketCount;
static int socketFakeSocketFamily;
static int socketFakeSocketType;
static int socketFakeSocketProtocol;

static int socketFakeSendToErrno;
static unsigned socketFakeSendToCount;
static int socketFakeSendToSocket = SOCKET_FAKE_NO_DESCRIPTOR;
static uint8_t socketFakeSendToPayload[SOCKET_FAKE_PAYLOAD_CAPACITY];
static size_t socketFakeSendToSize;
static int socketFakeSendToFlags;
static union SocketFakeAddress socketFakeSendToAddress;
static net_socklen_t socketFakeSendToAddressLength;

static unsigned socketFakeCloseCount;
static int socketFakeClosedSocket = SOCKET_FAKE_NO_DESCRIPTOR;

/* Wide enough for an answer of either family. */
static struct net_sockaddr_in6 socketFakeAnswerAddresses[SOCKET_FAKE_ANSWER_CAPACITY];
static struct zsock_addrinfo socketFakeAnswers[SOCKET_FAKE_ANSWER_CAPACITY];
static size_t socketFakeAnswerCount;
static uint32_t socketFakeLookupResult;
static int socketFakeLookupFamily = NET_AF_INET;
static int socketFakeLookupReturn;
static int socketFakeNumericHostReturn = DNS_EAI_FAIL;
static int socketFakeHintsFamilyOfCall[SOCKET_FAKE_MAX_RECORDED_LOOKUPS];
static int socketFakeHintsFlagsOfCall[SOCKET_FAKE_MAX_RECORDED_LOOKUPS];

static unsigned socketFakeGetAddrInfoCount;
/* A copy: the caller's host is often on a stack that is gone by the time a
 * test asks. */
static char socketFakeHostCopy[256];
static const char* socketFakeHost;
static const char* socketFakeService;
static int socketFakeHintsFamily = SOCKET_FAKE_NO_HINTS;
static int socketFakeHintsSocketType = SOCKET_FAKE_NO_HINTS;
static unsigned socketFakeFreeAddrInfoCount;
static const struct zsock_addrinfo* socketFakeFreed;

static int socketFakeConnectResult;
static int socketFakeConnectErrno;
static unsigned socketFakeConnectCount;
static int socketFakeConnectSocket = SOCKET_FAKE_NO_DESCRIPTOR;
static union SocketFakeAddress socketFakeConnectAddress;
static net_socklen_t socketFakeConnectAddressLength;

static int socketFakeFcntlResult;
static int socketFakeFcntlErrno;
static unsigned socketFakeFcntlCount;
static int socketFakeFcntlSocket = SOCKET_FAKE_NO_DESCRIPTOR;
static int socketFakeFcntlCommand;
static int socketFakeFcntlFlags;
static unsigned socketFakeFcntlCountBeforeConnect;

static int socketFakePollResult = 1;
static int socketFakePollErrno;
static short socketFakePollRevents = ZSOCK_POLLOUT;
static unsigned socketFakePollCount;
static int socketFakePollDescriptorCount;
static int socketFakePollSocket = SOCKET_FAKE_NO_DESCRIPTOR;
static short socketFakePollEvents;
static int socketFakePollTimeoutMs;

static int socketFakeSocketError;
static int socketFakeIpMtu;
static int socketFakeIpv6Mtu;
static int socketFakeGetSockOptErrno;
static unsigned socketFakeGetSockOptCount;
static int socketFakeGetSockOptSocket = SOCKET_FAKE_NO_DESCRIPTOR;
static int socketFakeGetSockOptLevel;
static int socketFakeGetSockOptName;

static uint8_t socketFakeRecvData[SOCKET_FAKE_PAYLOAD_CAPACITY];
static size_t socketFakeRecvDataSize;
static ssize_t socketFakeRecvResult = -1;
static int socketFakeRecvErrno = EAGAIN;
static unsigned socketFakeRecvCount;
static int socketFakeRecvSocket = SOCKET_FAKE_NO_DESCRIPTOR;
static size_t socketFakeRecvSize;
static int socketFakeRecvFlags;

enum
{
    SOCKET_FAKE_OPTION_BYTES = 64
};

struct SocketFakeOption
{
    const void* Pointer;
    size_t Size;
    int Level;
    int Name;
    int Value;
    unsigned ConnectCount;
    uint8_t Bytes[SOCKET_FAKE_OPTION_BYTES];
};

static struct SocketFakeOption socketFakeOptionsSet[SOCKET_FAKE_OPTION_CAPACITY];
static unsigned socketFakeSetSockOptCount;
static int socketFakeSetSockOptSocket = SOCKET_FAKE_NO_DESCRIPTOR;
static unsigned socketFakeConnectCountAtFirstSetSockOpt;
static struct SocketFakeOption socketFakeOptionsRefused[SOCKET_FAKE_OPTION_CAPACITY];
static unsigned socketFakeOptionsRefusedCount;

static int socketFakeSendAllResult;
static unsigned socketFakeSendAllCount;
static int socketFakeSendAllSocket = SOCKET_FAKE_NO_DESCRIPTOR;
static uint8_t socketFakeSendAllPayload[SOCKET_FAKE_PAYLOAD_CAPACITY];
static size_t socketFakeSendAllSize;
static int socketFakeSendAllFlags;
static int64_t socketFakeSendAllTimeoutMs;
static bool socketFakeSendAllAskedHowMuchWasSent;

static void SocketFake_AddAnswer(int family, const void* address, size_t size);
static void SocketFake_AddDefaultAnswer(void);

/* As many bytes as the caller said its address holds, and no more than the
 * fake has room for. */
static size_t SocketFake_AddressBytes(net_socklen_t length)
{
    size_t bytes = (size_t) length;
    if (bytes > sizeof(union SocketFakeAddress))
    {
        bytes = sizeof(union SocketFakeAddress);
    }
    return bytes;
}

void ZephyrSocketFake_Reset(void)
{
    socketFakeSocketResult = SOCKET_FAKE_DEFAULT_DESCRIPTOR;
    socketFakeSocketCount = 0;
    socketFakeSocketFamily = 0;
    socketFakeSocketType = 0;
    socketFakeSocketProtocol = 0;
    socketFakeSendToErrno = 0;
    socketFakeSendToCount = 0;
    socketFakeSendToSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    (void) memset(socketFakeSendToPayload, 0, sizeof(socketFakeSendToPayload));
    socketFakeSendToSize = 0;
    socketFakeSendToFlags = 0;
    (void) memset(&socketFakeSendToAddress, 0, sizeof(socketFakeSendToAddress));
    socketFakeSendToAddressLength = 0;
    socketFakeCloseCount = 0;
    socketFakeClosedSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    socketFakeLookupResult = 0;
    socketFakeLookupFamily = NET_AF_INET;
    socketFakeLookupReturn = 0;
    socketFakeNumericHostReturn = DNS_EAI_FAIL;
    (void) memset(socketFakeHintsFamilyOfCall, 0, sizeof(socketFakeHintsFamilyOfCall));
    (void) memset(socketFakeHintsFlagsOfCall, 0, sizeof(socketFakeHintsFlagsOfCall));
    (void) memset(socketFakeAnswerAddresses, 0, sizeof(socketFakeAnswerAddresses));
    (void) memset(socketFakeAnswers, 0, sizeof(socketFakeAnswers));
    socketFakeAnswerCount = 0;
    socketFakeGetAddrInfoCount = 0;
    socketFakeHost = NULL;
    socketFakeService = NULL;
    socketFakeHintsFamily = SOCKET_FAKE_NO_HINTS;
    socketFakeHintsSocketType = SOCKET_FAKE_NO_HINTS;
    socketFakeFreeAddrInfoCount = 0;
    socketFakeFreed = NULL;
    socketFakeSendAllResult = 0;
    socketFakeSendAllCount = 0;
    socketFakeSendAllSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    (void) memset(socketFakeSendAllPayload, 0, sizeof(socketFakeSendAllPayload));
    socketFakeSendAllSize = 0;
    socketFakeSendAllFlags = 0;
    socketFakeSendAllTimeoutMs = 0;
    socketFakeSendAllAskedHowMuchWasSent = false;
    (void) memset(socketFakeOptionsSet, 0, sizeof(socketFakeOptionsSet));
    socketFakeSetSockOptCount = 0;
    socketFakeSetSockOptSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    socketFakeConnectCountAtFirstSetSockOpt = 0;
    (void) memset(socketFakeOptionsRefused, 0, sizeof(socketFakeOptionsRefused));
    socketFakeOptionsRefusedCount = 0;
    (void) memset(socketFakeRecvData, 0, sizeof(socketFakeRecvData));
    socketFakeRecvDataSize = 0;
    socketFakeRecvResult = -1;
    socketFakeRecvErrno = EAGAIN;
    socketFakeRecvCount = 0;
    socketFakeRecvSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    socketFakeRecvSize = 0;
    socketFakeRecvFlags = 0;
    socketFakeSocketError = 0;
    socketFakeIpMtu = 0;
    socketFakeIpv6Mtu = 0;
    socketFakeGetSockOptErrno = 0;
    socketFakeGetSockOptCount = 0;
    socketFakeGetSockOptSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    socketFakeGetSockOptLevel = 0;
    socketFakeGetSockOptName = 0;
    socketFakePollResult = 1;
    socketFakePollErrno = 0;
    socketFakePollRevents = ZSOCK_POLLOUT;
    socketFakePollCount = 0;
    socketFakePollDescriptorCount = 0;
    socketFakePollSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    socketFakePollEvents = 0;
    socketFakePollTimeoutMs = 0;
    socketFakeFcntlResult = 0;
    socketFakeFcntlErrno = 0;
    socketFakeFcntlCount = 0;
    socketFakeFcntlSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    socketFakeFcntlCommand = 0;
    socketFakeFcntlFlags = 0;
    socketFakeFcntlCountBeforeConnect = 0;
    socketFakeConnectResult = 0;
    socketFakeConnectErrno = 0;
    socketFakeConnectCount = 0;
    socketFakeConnectSocket = SOCKET_FAKE_NO_DESCRIPTOR;
    (void) memset(&socketFakeConnectAddress, 0, sizeof(socketFakeConnectAddress));
    socketFakeConnectAddressLength = 0;
}

void ZephyrSocketFake_SetLookupResult(uint32_t address)
{
    socketFakeLookupResult = address;
}

void ZephyrSocketFake_SetLookupFamily(int family)
{
    socketFakeLookupFamily = family;
}

void ZephyrSocketFake_SetLookupReturn(int value)
{
    socketFakeLookupReturn = value;
}

void ZephyrSocketFake_SetNumericHostReturn(int value)
{
    socketFakeNumericHostReturn = value;
}

int ZephyrSocketFake_HintsFamilyOfCall(unsigned call)
{
    return (call < (unsigned) SOCKET_FAKE_MAX_RECORDED_LOOKUPS) ? socketFakeHintsFamilyOfCall[call]
                                                                : SOCKET_FAKE_NO_HINTS;
}

int ZephyrSocketFake_HintsFlagsOfCall(unsigned call)
{
    return (call < (unsigned) SOCKET_FAKE_MAX_RECORDED_LOOKUPS) ? socketFakeHintsFlagsOfCall[call]
                                                                : SOCKET_FAKE_NO_HINTS;
}

void ZephyrSocketFake_AddLookupIpv4Answer(uint32_t address)
{
    struct net_sockaddr_in sin = {0};
    sin.sin_family = NET_AF_INET;
    sin.sin_addr.s_addr = net_htonl(address);
    SocketFake_AddAnswer(NET_AF_INET, &sin, sizeof(sin));
}

void ZephyrSocketFake_AddLookupIpv6Answer(const uint8_t* address, uint8_t scope)
{
    struct net_sockaddr_in6 sin6 = {0};
    sin6.sin6_family = NET_AF_INET6;
    (void) memcpy(sin6.sin6_addr.s6_addr, address, sizeof(sin6.sin6_addr.s6_addr));
    sin6.sin6_scope_id = scope;
    SocketFake_AddAnswer(NET_AF_INET6, &sin6, sizeof(sin6));
}

void ZephyrSocketFake_ForgetLookupAnswers(void)
{
    socketFakeAnswerCount = 0U;
}

/* Chained in the order added, as a lookup's answers are. One past the
 * capacity is dropped: a test that needs more raises the capacity. */
static void SocketFake_AddAnswer(int family, const void* address, size_t size)
{
    if (socketFakeAnswerCount < (size_t) SOCKET_FAKE_ANSWER_CAPACITY)
    {
        struct zsock_addrinfo* answer = &socketFakeAnswers[socketFakeAnswerCount];
        (void) memcpy(&socketFakeAnswerAddresses[socketFakeAnswerCount], address, size);
        answer->ai_next = NULL;
        answer->ai_family = family;
        answer->ai_addrlen = (net_socklen_t) size;
        answer->ai_addr = (struct net_sockaddr*) &socketFakeAnswerAddresses[socketFakeAnswerCount];
        if (socketFakeAnswerCount > 0U)
        {
            socketFakeAnswers[socketFakeAnswerCount - 1U].ai_next = answer;
        }
        socketFakeAnswerCount++;
    }
}

unsigned ZephyrSocketFake_GetAddrInfoCallCount(void)
{
    return socketFakeGetAddrInfoCount;
}

const char* ZephyrSocketFake_LastHost(void)
{
    return socketFakeHost;
}

const char* ZephyrSocketFake_LastService(void)
{
    return socketFakeService;
}

int ZephyrSocketFake_LastHintsFamily(void)
{
    return socketFakeHintsFamily;
}

int ZephyrSocketFake_LastHintsSocketType(void)
{
    return socketFakeHintsSocketType;
}

unsigned ZephyrSocketFake_FreeAddrInfoCallCount(void)
{
    return socketFakeFreeAddrInfoCount;
}

const struct zsock_addrinfo* ZephyrSocketFake_LastFreed(void)
{
    return socketFakeFreed;
}

int zsock_getaddrinfo(
    const char* host,
    const char* service,
    const struct zsock_addrinfo* hints,
    struct zsock_addrinfo** res
)
{
    int flags = (hints != NULL) ? hints->ai_flags : 0;
    if (socketFakeGetAddrInfoCount < (unsigned) SOCKET_FAKE_MAX_RECORDED_LOOKUPS)
    {
        socketFakeHintsFamilyOfCall[socketFakeGetAddrInfoCount] =
            (hints != NULL) ? hints->ai_family : SOCKET_FAKE_NO_HINTS;
        socketFakeHintsFlagsOfCall[socketFakeGetAddrInfoCount] = flags;
    }
    int lookupReturn = ((flags & ZSOCK_AI_NUMERICHOST) != 0) ? socketFakeNumericHostReturn : socketFakeLookupReturn;
    socketFakeGetAddrInfoCount++;
    socketFakeHost = NULL;
    if (host != NULL)
    {
        size_t length = strlen(host);
        if (length >= sizeof(socketFakeHostCopy))
        {
            length = sizeof(socketFakeHostCopy) - 1U;
        }
        (void) memcpy(socketFakeHostCopy, host, length);
        socketFakeHostCopy[length] = '\0';
        socketFakeHost = socketFakeHostCopy;
    }
    socketFakeService = service;
    socketFakeHintsFamily = (hints != NULL) ? hints->ai_family : SOCKET_FAKE_NO_HINTS;
    socketFakeHintsSocketType = (hints != NULL) ? hints->ai_socktype : SOCKET_FAKE_NO_HINTS;
    *res = NULL;
    if (lookupReturn == 0)
    {
        if (socketFakeAnswerCount == 0U)
        {
            SocketFake_AddDefaultAnswer();
        }
        *res = &socketFakeAnswers[0];
    }
    return lookupReturn;
}

/* The one IPv4 answer a test that added none is given, stamped with whatever
 * family it set. */
static void SocketFake_AddDefaultAnswer(void)
{
    struct net_sockaddr_in sin = {0};
    sin.sin_family = (net_sa_family_t) socketFakeLookupFamily;
    sin.sin_addr.s_addr = net_htonl(socketFakeLookupResult);
    SocketFake_AddAnswer(socketFakeLookupFamily, &sin, sizeof(sin));
}

void zsock_freeaddrinfo(struct zsock_addrinfo* ai)
{
    socketFakeFreeAddrInfoCount++;
    socketFakeFreed = ai;
}

void ZephyrSocketFake_SetSocketResult(int result)
{
    socketFakeSocketResult = result;
}

unsigned ZephyrSocketFake_SocketCallCount(void)
{
    return socketFakeSocketCount;
}

int ZephyrSocketFake_LastSocketFamily(void)
{
    return socketFakeSocketFamily;
}

int ZephyrSocketFake_LastSocketType(void)
{
    return socketFakeSocketType;
}

int ZephyrSocketFake_LastSocketProtocol(void)
{
    return socketFakeSocketProtocol;
}

void ZephyrSocketFake_SetSendToFailure(int err)
{
    socketFakeSendToErrno = err;
}

unsigned ZephyrSocketFake_SendToCallCount(void)
{
    return socketFakeSendToCount;
}

int ZephyrSocketFake_LastSendToSocket(void)
{
    return socketFakeSendToSocket;
}

const void* ZephyrSocketFake_LastSendToPayload(void)
{
    return socketFakeSendToPayload;
}

size_t ZephyrSocketFake_LastSendToSize(void)
{
    return socketFakeSendToSize;
}

int ZephyrSocketFake_LastSendToFlags(void)
{
    return socketFakeSendToFlags;
}

const struct net_sockaddr_in* ZephyrSocketFake_LastSendToAddress(void)
{
    return &socketFakeSendToAddress.In;
}

const struct net_sockaddr_in6* ZephyrSocketFake_LastSendToIpv6Address(void)
{
    return &socketFakeSendToAddress.In6;
}

uint32_t ZephyrSocketFake_LastSendToAddressLength(void)
{
    return socketFakeSendToAddressLength;
}

unsigned ZephyrSocketFake_CloseCallCount(void)
{
    return socketFakeCloseCount;
}

int ZephyrSocketFake_LastClosedSocket(void)
{
    return socketFakeClosedSocket;
}

int zsock_socket(int family, int type, int proto)
{
    socketFakeSocketCount++;
    socketFakeSocketFamily = family;
    socketFakeSocketType = type;
    socketFakeSocketProtocol = proto;
    if (socketFakeSocketResult < 0)
    {
        errno = ENFILE;
    }
    return socketFakeSocketResult;
}

ssize_t zsock_sendto(
    int sock,
    const void* buf,
    size_t len,
    int flags,
    const struct net_sockaddr* dest_addr,
    net_socklen_t addrlen
)
{
    socketFakeSendToCount++;
    socketFakeSendToSocket = sock;
    socketFakeSendToSize = len;
    socketFakeSendToFlags = flags;
    socketFakeSendToAddressLength = addrlen;
    if (len <= sizeof(socketFakeSendToPayload))
    {
        (void) memcpy(socketFakeSendToPayload, buf, len);
    }
    if (dest_addr != NULL)
    {
        (void) memcpy(&socketFakeSendToAddress, dest_addr, SocketFake_AddressBytes(addrlen));
    }
    ssize_t result = (ssize_t) len;
    if (socketFakeSendToErrno != 0)
    {
        errno = socketFakeSendToErrno;
        result = -1;
    }
    return result;
}

int zsock_close(int sock)
{
    socketFakeCloseCount++;
    socketFakeClosedSocket = sock;
    return 0;
}

void ZephyrSocketFake_SetConnectResult(int result, int err)
{
    socketFakeConnectResult = result;
    socketFakeConnectErrno = err;
}

unsigned ZephyrSocketFake_ConnectCallCount(void)
{
    return socketFakeConnectCount;
}

int ZephyrSocketFake_LastConnectSocket(void)
{
    return socketFakeConnectSocket;
}

const struct net_sockaddr_in* ZephyrSocketFake_LastConnectAddress(void)
{
    return &socketFakeConnectAddress.In;
}

const struct net_sockaddr_in6* ZephyrSocketFake_LastConnectIpv6Address(void)
{
    return &socketFakeConnectAddress.In6;
}

uint32_t ZephyrSocketFake_LastConnectAddressLength(void)
{
    return socketFakeConnectAddressLength;
}

int zsock_connect(int sock, const struct net_sockaddr* addr, net_socklen_t addrlen)
{
    socketFakeConnectCount++;
    socketFakeConnectSocket = sock;
    socketFakeConnectAddressLength = addrlen;
    (void) memcpy(&socketFakeConnectAddress, addr, SocketFake_AddressBytes(addrlen));
    if (socketFakeConnectResult < 0)
    {
        errno = socketFakeConnectErrno;
    }
    return socketFakeConnectResult;
}

void ZephyrSocketFake_SetFcntlResult(int result, int err)
{
    socketFakeFcntlResult = result;
    socketFakeFcntlErrno = err;
}

unsigned ZephyrSocketFake_FcntlCallCount(void)
{
    return socketFakeFcntlCount;
}

int ZephyrSocketFake_LastFcntlSocket(void)
{
    return socketFakeFcntlSocket;
}

int ZephyrSocketFake_LastFcntlCommand(void)
{
    return socketFakeFcntlCommand;
}

int ZephyrSocketFake_LastFcntlFlags(void)
{
    return socketFakeFcntlFlags;
}

unsigned ZephyrSocketFake_FcntlCallsBeforeConnect(void)
{
    return socketFakeFcntlCountBeforeConnect;
}

int zsock_fcntl(int sock, int cmd, int flags)
{
    socketFakeFcntlCount++;
    if (socketFakeConnectCount == 0U)
    {
        socketFakeFcntlCountBeforeConnect++;
    }
    socketFakeFcntlSocket = sock;
    socketFakeFcntlCommand = cmd;
    socketFakeFcntlFlags = flags;
    if (socketFakeFcntlResult < 0)
    {
        errno = socketFakeFcntlErrno;
    }
    return socketFakeFcntlResult;
}

void ZephyrSocketFake_SetPollResult(int result, int err)
{
    socketFakePollResult = result;
    socketFakePollErrno = err;
}

void ZephyrSocketFake_SetPollRevents(short revents)
{
    socketFakePollRevents = revents;
}

unsigned ZephyrSocketFake_PollCallCount(void)
{
    return socketFakePollCount;
}

int ZephyrSocketFake_LastPollCount(void)
{
    return socketFakePollDescriptorCount;
}

int ZephyrSocketFake_LastPollSocket(void)
{
    return socketFakePollSocket;
}

short ZephyrSocketFake_LastPollEvents(void)
{
    return socketFakePollEvents;
}

int ZephyrSocketFake_LastPollTimeoutMs(void)
{
    return socketFakePollTimeoutMs;
}

int zsock_poll(struct zsock_pollfd* fds, int nfds, int timeout)
{
    socketFakePollCount++;
    socketFakePollDescriptorCount = nfds;
    socketFakePollSocket = fds[0].fd;
    socketFakePollEvents = fds[0].events;
    socketFakePollTimeoutMs = timeout;
    if (socketFakePollResult > 0)
    {
        fds[0].revents = socketFakePollRevents;
    }
    if (socketFakePollResult < 0)
    {
        errno = socketFakePollErrno;
    }
    return socketFakePollResult;
}

void ZephyrSocketFake_SetSocketError(int err)
{
    socketFakeSocketError = err;
}

void ZephyrSocketFake_SetIpMtu(int mtu)
{
    socketFakeIpMtu = mtu;
}

void ZephyrSocketFake_SetIpv6Mtu(int mtu)
{
    socketFakeIpv6Mtu = mtu;
}

void ZephyrSocketFake_SetGetSockOptFailure(int err)
{
    socketFakeGetSockOptErrno = err;
}

unsigned ZephyrSocketFake_GetSockOptCallCount(void)
{
    return socketFakeGetSockOptCount;
}

int ZephyrSocketFake_LastGetSockOptSocket(void)
{
    return socketFakeGetSockOptSocket;
}

int ZephyrSocketFake_LastGetSockOptLevel(void)
{
    return socketFakeGetSockOptLevel;
}

int ZephyrSocketFake_LastGetSockOptName(void)
{
    return socketFakeGetSockOptName;
}

int zsock_getsockopt(int sock, int level, int optname, void* optval, net_socklen_t* optlen)
{
    socketFakeGetSockOptCount++;
    socketFakeGetSockOptSocket = sock;
    socketFakeGetSockOptLevel = level;
    socketFakeGetSockOptName = optname;
    int result = 0;
    if (socketFakeGetSockOptErrno != 0)
    {
        errno = socketFakeGetSockOptErrno;
        result = -1;
    }
    else if (*optlen >= sizeof(int))
    {
        const int* answer = &socketFakeSocketError;
        if ((level == NET_IPPROTO_IP) && (optname == ZSOCK_IP_MTU))
        {
            answer = &socketFakeIpMtu;
        }
        if ((level == NET_IPPROTO_IPV6) && (optname == ZSOCK_IPV6_MTU))
        {
            answer = &socketFakeIpv6Mtu;
        }
        (void) memcpy(optval, answer, sizeof(int));
        *optlen = sizeof(int);
    }
    else
    {
        errno = EINVAL;
        result = -1;
    }
    return result;
}

void ZephyrSocketFake_SetRecvData(const void* data, size_t size)
{
    socketFakeRecvDataSize = (size <= sizeof(socketFakeRecvData)) ? size : sizeof(socketFakeRecvData);
    (void) memcpy(socketFakeRecvData, data, socketFakeRecvDataSize);
}

void ZephyrSocketFake_SetRecvResult(ssize_t result, int err)
{
    socketFakeRecvResult = result;
    socketFakeRecvErrno = err;
}

unsigned ZephyrSocketFake_RecvCallCount(void)
{
    return socketFakeRecvCount;
}

int ZephyrSocketFake_LastRecvSocket(void)
{
    return socketFakeRecvSocket;
}

size_t ZephyrSocketFake_LastRecvSize(void)
{
    return socketFakeRecvSize;
}

int ZephyrSocketFake_LastRecvFlags(void)
{
    return socketFakeRecvFlags;
}

ssize_t zsock_recv(int sock, void* buf, size_t max_len, int flags)
{
    socketFakeRecvCount++;
    socketFakeRecvSocket = sock;
    socketFakeRecvSize = max_len;
    socketFakeRecvFlags = flags;
    ssize_t result = socketFakeRecvResult;
    if (max_len == 0U)
    {
        /* As Zephyr does: no bytes requested, so none are read. */
        result = 0;
    }
    else if (socketFakeRecvDataSize > 0U)
    {
        size_t handed = (socketFakeRecvDataSize <= max_len) ? socketFakeRecvDataSize : max_len;
        (void) memcpy(buf, socketFakeRecvData, handed);
        result = (ssize_t) handed;
    }
    else if (result < 0)
    {
        errno = socketFakeRecvErrno;
    }
    else
    {
        /* a peer that has closed */
    }
    return result;
}

void ZephyrSocketFake_SetSetSockOptFailure(int level, int optname, int err)
{
    if (socketFakeOptionsRefusedCount < SOCKET_FAKE_OPTION_CAPACITY)
    {
        socketFakeOptionsRefused[socketFakeOptionsRefusedCount].Level = level;
        socketFakeOptionsRefused[socketFakeOptionsRefusedCount].Name = optname;
        socketFakeOptionsRefused[socketFakeOptionsRefusedCount].Value = err;
        socketFakeOptionsRefusedCount++;
    }
}

unsigned ZephyrSocketFake_SetSockOptCallCount(void)
{
    return socketFakeSetSockOptCount;
}

int ZephyrSocketFake_LastSetSockOptSocket(void)
{
    return socketFakeSetSockOptSocket;
}

static const struct SocketFakeOption* SocketFake_FindOption(
    const struct SocketFakeOption* options,
    unsigned count,
    int level,
    int optname
)
{
    const struct SocketFakeOption* found = NULL;
    for (unsigned index = 0; index < count; index++)
    {
        if ((options[index].Level == level) && (options[index].Name == optname))
        {
            found = &options[index];
        }
    }
    return found;
}

static unsigned SocketFake_OptionsRecorded(void)
{
    return (socketFakeSetSockOptCount < SOCKET_FAKE_OPTION_CAPACITY) ? socketFakeSetSockOptCount
                                                                     : SOCKET_FAKE_OPTION_CAPACITY;
}

bool ZephyrSocketFake_SetSockOptWasCalled(int level, int optname)
{
    return SocketFake_FindOption(socketFakeOptionsSet, SocketFake_OptionsRecorded(), level, optname) != NULL;
}

int ZephyrSocketFake_SetSockOptValue(int level, int optname)
{
    const struct SocketFakeOption* found =
        SocketFake_FindOption(socketFakeOptionsSet, SocketFake_OptionsRecorded(), level, optname);
    return (found != NULL) ? found->Value : -1;
}

const void* ZephyrSocketFake_SetSockOptPointer(int level, int optname)
{
    const struct SocketFakeOption* found =
        SocketFake_FindOption(socketFakeOptionsSet, SocketFake_OptionsRecorded(), level, optname);
    return (found != NULL) ? found->Pointer : NULL;
}

size_t ZephyrSocketFake_SetSockOptSize(int level, int optname)
{
    const struct SocketFakeOption* found =
        SocketFake_FindOption(socketFakeOptionsSet, SocketFake_OptionsRecorded(), level, optname);
    return (found != NULL) ? found->Size : 0U;
}

const void* ZephyrSocketFake_SetSockOptBytes(int level, int optname)
{
    const struct SocketFakeOption* found =
        SocketFake_FindOption(socketFakeOptionsSet, SocketFake_OptionsRecorded(), level, optname);
    return (found != NULL) ? found->Bytes : NULL;
}

unsigned ZephyrSocketFake_ConnectCallsBeforeSetSockOpt(int level, int optname)
{
    const struct SocketFakeOption* found =
        SocketFake_FindOption(socketFakeOptionsSet, SocketFake_OptionsRecorded(), level, optname);
    return (found != NULL) ? found->ConnectCount : 0U;
}

unsigned ZephyrSocketFake_ConnectCallsBeforeFirstSetSockOpt(void)
{
    return socketFakeConnectCountAtFirstSetSockOpt;
}

int zsock_setsockopt(int sock, int level, int optname, const void* optval, net_socklen_t optlen)
{
    if (socketFakeSetSockOptCount == 0U)
    {
        socketFakeConnectCountAtFirstSetSockOpt = socketFakeConnectCount;
    }
    if (socketFakeSetSockOptCount < SOCKET_FAKE_OPTION_CAPACITY)
    {
        struct SocketFakeOption* slot = &socketFakeOptionsSet[socketFakeSetSockOptCount];
        slot->Level = level;
        slot->Name = optname;
        slot->Value = -1;
        slot->Pointer = optval;
        slot->Size = optlen;
        slot->ConnectCount = socketFakeConnectCount;
        (void) memset(slot->Bytes, 0, sizeof(slot->Bytes));
        if (optval != NULL)
        {
            (void) memcpy(slot->Bytes, optval, (optlen < sizeof(slot->Bytes)) ? optlen : sizeof(slot->Bytes));
        }
        if ((optval != NULL) && (optlen == sizeof(int)))
        {
            (void) memcpy(&slot->Value, optval, sizeof(int));
        }
    }
    socketFakeSetSockOptCount++;
    socketFakeSetSockOptSocket = sock;
    int result = 0;
    const struct SocketFakeOption* refused =
        SocketFake_FindOption(socketFakeOptionsRefused, socketFakeOptionsRefusedCount, level, optname);
    if (refused != NULL)
    {
        errno = refused->Value;
        result = -1;
    }
    return result;
}

void ZephyrSocketFake_SetSendAllResult(int result)
{
    socketFakeSendAllResult = result;
}

unsigned ZephyrSocketFake_SendAllCallCount(void)
{
    return socketFakeSendAllCount;
}

int ZephyrSocketFake_LastSendAllSocket(void)
{
    return socketFakeSendAllSocket;
}

const void* ZephyrSocketFake_LastSendAllPayload(void)
{
    return socketFakeSendAllPayload;
}

size_t ZephyrSocketFake_LastSendAllSize(void)
{
    return socketFakeSendAllSize;
}

int ZephyrSocketFake_LastSendAllFlags(void)
{
    return socketFakeSendAllFlags;
}

int64_t ZephyrSocketFake_LastSendAllTimeoutMs(void)
{
    return socketFakeSendAllTimeoutMs;
}

bool ZephyrSocketFake_LastSendAllAskedHowMuchWasSent(void)
{
    return socketFakeSendAllAskedHowMuchWasSent;
}

int zsock_send_all(int sock, const void* buf, size_t len, int flags, k_timeout_t timeout, size_t* sent_len)
{
    socketFakeSendAllCount++;
    socketFakeSendAllSocket = sock;
    socketFakeSendAllSize = len;
    socketFakeSendAllFlags = flags;
    socketFakeSendAllTimeoutMs = timeout.ticks;
    socketFakeSendAllAskedHowMuchWasSent = (sent_len != NULL);
    if (len <= sizeof(socketFakeSendAllPayload))
    {
        (void) memcpy(socketFakeSendAllPayload, buf, len);
    }
    if (sent_len != NULL)
    {
        *sent_len = (socketFakeSendAllResult == 0) ? len : 0U;
    }
    return socketFakeSendAllResult;
}
