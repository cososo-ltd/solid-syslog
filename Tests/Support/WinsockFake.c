#include "WinsockFake.h"
#include "SafeString.h"
#include "SolidSyslogTunables.h"
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>

enum
{
    WINSOCKFAKE_MAX_BUFFER_SIZE = SOLIDSYSLOG_MAX_MESSAGE_SIZE,
    WINSOCKFAKE_MAX_HOSTNAME_SIZE = 256,
    WINSOCKFAKE_MAX_SEND_CALLS = 8,
    WINSOCKFAKE_MAX_SETSOCKOPT_CALLS = 16,
    WINSOCKFAKE_MAX_FIONBIO_CALLS = 8,
    WINSOCKFAKE_MAX_ANSWERS = 4
};

static bool sendtoFails;
static bool nextSendtoShouldFailWithLastError;
static int nextSendtoLastError;
static int sendtoCallCount;
static char lastBufCopy[WINSOCKFAKE_MAX_BUFFER_SIZE];
static size_t lastLen;
static int lastFlags;
static struct sockaddr_in lastAddr;
static struct sockaddr_in6 lastAddr6;
static int lastAddrLen;
static SOCKET lastSendtoFd;

static int ipMtuValue;
static bool ipMtuLookupFails;
static int ipv6MtuValue;
static bool ipv6MtuLookupFails;
static int getSockOptCallCount;

static bool socketFails;
static int socketCallCount;
static SOCKET socketFd;
static int lastSocketDomain;
static int lastSocketType;

static bool connectFails;
static int connectCallCount;
static SOCKET lastConnectFd;
static struct sockaddr_in lastConnectAddr;
static struct sockaddr_in6 lastConnectAddr6;
static int lastConnectAddrLen;
static char lastConnectAddrString[INET6_ADDRSTRLEN];

static bool sendFails;
static bool sendReturnOverride;
static int sendReturnValue;
static int sendCallCount;
static char sendBufCopy[WINSOCKFAKE_MAX_SEND_CALLS][WINSOCKFAKE_MAX_BUFFER_SIZE];
static size_t sendLenCopy[WINSOCKFAKE_MAX_SEND_CALLS];
static int sendFlagsCopy[WINSOCKFAKE_MAX_SEND_CALLS];
static SOCKET lastSendFd;

static int recvCallCount;
static int recvReturn;
static SOCKET lastRecvFd;
static const void* lastRecvBuf;
static size_t lastRecvLen;
static int lastRecvFlags;
static bool nextRecvShouldFailWithLastError;
static int nextRecvLastError;

static bool connectFailWithLastError;
static int connectLastErrorOnFail;

static int soError;
static bool soErrorLookupFails;
static int lastGetSockOptLevel;
static int lastGetSockOptOptname;

static bool ioctlSocketFails;
static int ioctlSocketCallCount;
static SOCKET lastIoctlSocketFd;
static long lastIoctlSocketCmd;
static u_long lastIoctlSocketArg;
static u_long fionbioArgs[WINSOCKFAKE_MAX_FIONBIO_CALLS];
static int fionbioCallCount;

static bool selectWritable;
static bool selectError;
static bool selectReturnOverride;
static int selectReturnValue;
static int selectCallCount;
static long lastSelectTimeoutSec;
static long lastSelectTimeoutUsec;

static int setSockOptCallCount;
static int lastSetSockOptLevel;
static int lastSetSockOptOptname;
static int setSockOptLevels[WINSOCKFAKE_MAX_SETSOCKOPT_CALLS];
static int setSockOptOptnames[WINSOCKFAKE_MAX_SETSOCKOPT_CALLS];
static int setSockOptValues[WINSOCKFAKE_MAX_SETSOCKOPT_CALLS];

static int closeCallCount;
static SOCKET lastClosedFd;

static char lastAddrString[INET6_ADDRSTRLEN];

static bool getAddrInfoFails;
static int getAddrInfoRefusedFlags;
static int getAddrInfoCallCount;
static char lastGetAddrInfoHostname[WINSOCKFAKE_MAX_HOSTNAME_SIZE];
static int lastGetAddrInfoSocktype;
static int lastGetAddrInfoFamily;
static int lastGetAddrInfoFlags;
static struct sockaddr_in6 fakeResolvedAddr;
static struct addrinfo fakeAddrInfo;
static const char* const WINSOCKFAKE_OWN_ADDRESS = "192.0.2.200";
static struct sockaddr_in6 answerAddrs[WINSOCKFAKE_MAX_ANSWERS];
static struct addrinfo answerInfos[WINSOCKFAKE_MAX_ANSWERS];
static size_t answerCount;
static int freeAddrInfoCallCount;

void WinsockFake_Reset(void)
{
    WSASetLastError(0);
    sendtoFails = false;
    nextSendtoShouldFailWithLastError = false;
    nextSendtoLastError = 0;
    sendtoCallCount = 0;
    lastBufCopy[0] = '\0';
    lastLen = 0;
    lastFlags = 0;
    lastAddr = (struct sockaddr_in) {0};
    lastAddr6 = (struct sockaddr_in6) {0};
    lastAddrLen = 0;
    lastSendtoFd = INVALID_SOCKET;

    socketFails = false;
    socketCallCount = 0;
    socketFd = INVALID_SOCKET;
    lastSocketDomain = 0;
    lastSocketType = 0;

    connectFails = false;
    connectCallCount = 0;
    lastConnectFd = INVALID_SOCKET;
    lastConnectAddr = (struct sockaddr_in) {0};
    lastConnectAddr6 = (struct sockaddr_in6) {0};
    lastConnectAddrLen = 0;
    lastConnectAddrString[0] = '\0';

    sendFails = false;
    sendReturnOverride = false;
    sendReturnValue = 0;
    sendCallCount = 0;
    for (int i = 0; i < WINSOCKFAKE_MAX_SEND_CALLS; i++)
    {
        sendBufCopy[i][0] = '\0';
        sendLenCopy[i] = 0;
        sendFlagsCopy[i] = 0;
    }
    lastSendFd = INVALID_SOCKET;

    recvCallCount = 0;
    recvReturn = SOCKET_ERROR;
    lastRecvFd = INVALID_SOCKET;
    lastRecvBuf = NULL;
    lastRecvLen = 0;
    lastRecvFlags = 0;
    nextRecvShouldFailWithLastError = false;
    nextRecvLastError = 0;

    connectFailWithLastError = false;
    connectLastErrorOnFail = 0;

    soError = 0;
    soErrorLookupFails = false;
    lastGetSockOptLevel = 0;
    lastGetSockOptOptname = 0;

    ioctlSocketFails = false;
    ioctlSocketCallCount = 0;
    lastIoctlSocketFd = INVALID_SOCKET;
    lastIoctlSocketCmd = 0;
    lastIoctlSocketArg = 0;
    fionbioCallCount = 0;
    for (int i = 0; i < WINSOCKFAKE_MAX_FIONBIO_CALLS; i++)
    {
        fionbioArgs[i] = 0;
    }

    selectWritable = true;
    selectError = false;
    selectReturnOverride = false;
    selectReturnValue = 0;
    selectCallCount = 0;
    lastSelectTimeoutSec = 0;
    lastSelectTimeoutUsec = 0;

    setSockOptCallCount = 0;
    lastSetSockOptLevel = 0;
    lastSetSockOptOptname = 0;
    for (int i = 0; i < WINSOCKFAKE_MAX_SETSOCKOPT_CALLS; i++)
    {
        setSockOptLevels[i] = 0;
        setSockOptOptnames[i] = 0;
        setSockOptValues[i] = 0;
    }
    getSockOptCallCount = 0;
    ipMtuValue = 0;
    ipMtuLookupFails = false;
    ipv6MtuValue = 0;
    ipv6MtuLookupFails = false;

    closeCallCount = 0;
    lastClosedFd = INVALID_SOCKET;

    lastAddrString[0] = '\0';

    getAddrInfoFails = false;
    getAddrInfoRefusedFlags = 0;
    getAddrInfoCallCount = 0;
    lastGetAddrInfoHostname[0] = '\0';
    lastGetAddrInfoSocktype = 0;
    lastGetAddrInfoFamily = 0;
    lastGetAddrInfoFlags = 0;
    freeAddrInfoCallCount = 0;
    fakeResolvedAddr = (struct sockaddr_in6) {0};
    fakeAddrInfo = (struct addrinfo) {0};
    answerCount = 0U;
}

/* socket configuration */

void WinsockFake_SetSocketFails(bool fails)
{
    socketFails = fails;
}

/* socket accessors */

int WinsockFake_SocketCallCount(void)
{
    return socketCallCount;
}

SOCKET WinsockFake_SocketFd(void)
{
    return socketFd;
}

int WinsockFake_SocketDomain(void)
{
    return lastSocketDomain;
}

int WinsockFake_SocketType(void)
{
    return lastSocketType;
}

/* sendto configuration */

void WinsockFake_SetSendtoFails(bool fails)
{
    sendtoFails = fails;
}

void WinsockFake_FailNextSendtoWithLastError(int wsaError)
{
    nextSendtoShouldFailWithLastError = true;
    nextSendtoLastError = wsaError;
}

void WinsockFake_SetIpMtu(int mtu)
{
    ipMtuValue = mtu;
}

void WinsockFake_SetIpMtuLookupFails(bool fails)
{
    ipMtuLookupFails = fails;
}

void WinsockFake_SetIpv6Mtu(int mtu)
{
    ipv6MtuValue = mtu;
}

void WinsockFake_SetIpv6MtuLookupFails(bool fails)
{
    ipv6MtuLookupFails = fails;
}

int WinsockFake_GetSockOptCallCount(void)
{
    return getSockOptCallCount;
}

int WinsockFake_LastGetSockOptLevel(void)
{
    return lastGetSockOptLevel;
}

int WinsockFake_LastGetSockOptOptname(void)
{
    return lastGetSockOptOptname;
}

void WinsockFake_SetSoError(int err)
{
    soError = err;
}

void WinsockFake_SetSoErrorLookupFails(bool fails)
{
    soErrorLookupFails = fails;
}

/* ioctlsocket configuration / accessors */

void WinsockFake_SetIoctlSocketFails(bool fails)
{
    ioctlSocketFails = fails;
}

int WinsockFake_IoctlSocketCallCount(void)
{
    return ioctlSocketCallCount;
}

SOCKET WinsockFake_LastIoctlSocketFd(void)
{
    return lastIoctlSocketFd;
}

long WinsockFake_LastIoctlSocketCmd(void)
{
    return lastIoctlSocketCmd;
}

u_long WinsockFake_LastIoctlSocketArg(void)
{
    return lastIoctlSocketArg;
}

int WinsockFake_FionbioCallCount(void)
{
    return fionbioCallCount;
}

u_long WinsockFake_FionbioArgAt(int callIndex)
{
    if (callIndex < 0 || callIndex >= WINSOCKFAKE_MAX_FIONBIO_CALLS)
    {
        return 0;
    }
    return fionbioArgs[callIndex];
}

/* select configuration / accessors */

void WinsockFake_SetSelectWritable(bool ready)
{
    selectWritable = ready;
}

void WinsockFake_SetSelectError(bool hasError)
{
    selectError = hasError;
}

void WinsockFake_SetSelectReturn(int value)
{
    selectReturnOverride = true;
    selectReturnValue = value;
}

int WinsockFake_SelectCallCount(void)
{
    return selectCallCount;
}

long WinsockFake_LastSelectTimeoutSec(void)
{
    return lastSelectTimeoutSec;
}

long WinsockFake_LastSelectTimeoutUsec(void)
{
    return lastSelectTimeoutUsec;
}

/* sendto accessors */

int WinsockFake_SendtoCallCount(void)
{
    return sendtoCallCount;
}

const char* WinsockFake_LastBufAsString(void)
{
    return lastBufCopy;
}

size_t WinsockFake_LastLen(void)
{
    return lastLen;
}

int WinsockFake_LastFlags(void)
{
    return lastFlags;
}

int WinsockFake_LastAddrFamily(void)
{
    return lastAddr.sin_family;
}

int WinsockFake_LastPort(void)
{
    return (lastAddr.sin_family == AF_INET6) ? ntohs(lastAddr6.sin6_port) : ntohs(lastAddr.sin_port);
}

const char* WinsockFake_LastAddrAsString(void)
{
    if (lastAddr.sin_family == AF_INET6)
    {
        inet_ntop(AF_INET6, &lastAddr6.sin6_addr, lastAddrString, sizeof(lastAddrString));
    }
    else
    {
        inet_ntop(AF_INET, &lastAddr.sin_addr, lastAddrString, sizeof(lastAddrString));
    }
    return lastAddrString;
}

unsigned long WinsockFake_LastAddrScopeId(void)
{
    return lastAddr6.sin6_scope_id;
}

int WinsockFake_LastAddrLen(void)
{
    return lastAddrLen;
}

SOCKET WinsockFake_LastSendtoFd(void)
{
    return lastSendtoFd;
}

/* connect configuration */

void WinsockFake_SetConnectFails(bool fails)
{
    connectFails = fails;
}

void WinsockFake_SetConnectFailsWithLastError(int wsaError)
{
    connectFailWithLastError = true;
    connectLastErrorOnFail = wsaError;
}

/* connect accessors */

int WinsockFake_ConnectCallCount(void)
{
    return connectCallCount;
}

SOCKET WinsockFake_LastConnectFd(void)
{
    return lastConnectFd;
}

int WinsockFake_LastConnectPort(void)
{
    return (lastConnectAddr.sin_family == AF_INET6) ? ntohs(lastConnectAddr6.sin6_port)
                                                    : ntohs(lastConnectAddr.sin_port);
}

const char* WinsockFake_LastConnectAddrAsString(void)
{
    if (lastConnectAddr.sin_family == AF_INET6)
    {
        inet_ntop(AF_INET6, &lastConnectAddr6.sin6_addr, lastConnectAddrString, sizeof(lastConnectAddrString));
    }
    else
    {
        inet_ntop(AF_INET, &lastConnectAddr.sin_addr, lastConnectAddrString, sizeof(lastConnectAddrString));
    }
    return lastConnectAddrString;
}

int WinsockFake_LastConnectAddrLen(void)
{
    return lastConnectAddrLen;
}

unsigned long WinsockFake_LastConnectScopeId(void)
{
    return lastConnectAddr6.sin6_scope_id;
}

/* send configuration */

void WinsockFake_SetSendFails(bool fails)
{
    sendFails = fails;
}

void WinsockFake_SetSendReturn(int value)
{
    sendReturnOverride = true;
    sendReturnValue = value;
}

/* send accessors */

int WinsockFake_SendCallCount(void)
{
    return sendCallCount;
}

const char* WinsockFake_SendBufAsString(int callIndex)
{
    if (callIndex < 0 || callIndex >= WINSOCKFAKE_MAX_SEND_CALLS)
    {
        return "";
    }
    return sendBufCopy[callIndex];
}

size_t WinsockFake_SendLen(int callIndex)
{
    if (callIndex < 0 || callIndex >= WINSOCKFAKE_MAX_SEND_CALLS)
    {
        return 0;
    }
    return sendLenCopy[callIndex];
}

int WinsockFake_SendFlags(int callIndex)
{
    if (callIndex < 0 || callIndex >= WINSOCKFAKE_MAX_SEND_CALLS)
    {
        return 0;
    }
    return sendFlagsCopy[callIndex];
}

SOCKET WinsockFake_LastSendFd(void)
{
    return lastSendFd;
}

/* recv configuration */

void WinsockFake_SetRecvReturn(int value)
{
    recvReturn = value;
}

void WinsockFake_FailNextRecvWithLastError(int wsaError)
{
    nextRecvShouldFailWithLastError = true;
    nextRecvLastError = wsaError;
}

/* recv accessors */

int WinsockFake_RecvCallCount(void)
{
    return recvCallCount;
}

SOCKET WinsockFake_LastRecvFd(void)
{
    return lastRecvFd;
}

const void* WinsockFake_LastRecvBuf(void)
{
    return lastRecvBuf;
}

size_t WinsockFake_LastRecvLen(void)
{
    return lastRecvLen;
}

int WinsockFake_LastRecvFlags(void)
{
    return lastRecvFlags;
}

/* setsockopt accessors */

int WinsockFake_SetSockOptCallCount(void)
{
    return setSockOptCallCount;
}

int WinsockFake_LastSetSockOptLevel(void)
{
    return lastSetSockOptLevel;
}

int WinsockFake_LastSetSockOptOptname(void)
{
    return lastSetSockOptOptname;
}

bool WinsockFake_HasSetSockOpt(int level, int optname)
{
    int recorded =
        setSockOptCallCount < WINSOCKFAKE_MAX_SETSOCKOPT_CALLS ? setSockOptCallCount : WINSOCKFAKE_MAX_SETSOCKOPT_CALLS;
    for (int i = 0; i < recorded; i++)
    {
        if (setSockOptLevels[i] == level && setSockOptOptnames[i] == optname)
        {
            return true;
        }
    }
    return false;
}

int WinsockFake_LastSetSockOptValue(int level, int optname)
{
    int recorded =
        setSockOptCallCount < WINSOCKFAKE_MAX_SETSOCKOPT_CALLS ? setSockOptCallCount : WINSOCKFAKE_MAX_SETSOCKOPT_CALLS;
    int value = 0;
    for (int i = 0; i < recorded; i++)
    {
        if (setSockOptLevels[i] == level && setSockOptOptnames[i] == optname)
        {
            value = setSockOptValues[i];
        }
    }
    return value;
}

/* closesocket accessors */

int WinsockFake_CloseCallCount(void)
{
    return closeCallCount;
}

SOCKET WinsockFake_LastClosedFd(void)
{
    return lastClosedFd;
}

/* getaddrinfo configuration */

void WinsockFake_SetGetAddrInfoFails(bool fails)
{
    getAddrInfoFails = fails;
}

void WinsockFake_SetGetAddrInfoRefusesFlags(int flags)
{
    getAddrInfoRefusedFlags = flags;
}

/* getaddrinfo accessors */

int WinsockFake_GetAddrInfoCallCount(void)
{
    return getAddrInfoCallCount;
}

const char* WinsockFake_LastGetAddrInfoHostname(void)
{
    return lastGetAddrInfoHostname;
}

int WinsockFake_LastGetAddrInfoSocktype(void)
{
    return lastGetAddrInfoSocktype;
}

int WinsockFake_LastGetAddrInfoFamily(void)
{
    return lastGetAddrInfoFamily;
}

int WinsockFake_LastGetAddrInfoFlags(void)
{
    return lastGetAddrInfoFlags;
}

/* Writes the literal into the slot and describes it in info. False where the
 * text is a literal of neither family. */
static bool FillFromLiteral(const char* literal, struct sockaddr_in6* slot, struct addrinfo* info)
{
    bool filled = true;
    char address[INET6_ADDRSTRLEN];
    struct sockaddr_in* sin = (struct sockaddr_in*) slot;
    SafeString_Copy(address, sizeof(address), (literal != NULL) ? literal : "");
    char* zone = strchr(address, '%');
    *slot = (struct sockaddr_in6) {0};
    *info = (struct addrinfo) {0};
    info->ai_addr = (struct sockaddr*) slot;
    if (zone != NULL)
    {
        *zone = '\0';
    }
    if (inet_pton(AF_INET, address, &sin->sin_addr) == 1)
    {
        sin->sin_family = AF_INET;
        info->ai_family = AF_INET;
        info->ai_addrlen = sizeof(struct sockaddr_in);
    }
    else if (inet_pton(AF_INET6, address, &slot->sin6_addr) == 1)
    {
        slot->sin6_family = AF_INET6;
        slot->sin6_scope_id = (zone != NULL) ? strtoul(zone + 1, NULL, 10) : 0U;
        info->ai_family = AF_INET6;
        info->ai_addrlen = sizeof(struct sockaddr_in6);
    }
    else
    {
        filled = false;
    }
    return filled;
}

static void LinkAnswer(struct addrinfo* info)
{
    if (answerCount > 0U)
    {
        answerInfos[answerCount - 1U].ai_next = info;
    }
    answerCount++;
}

void WinsockFake_AddGetAddrInfoAnswer(const char* literal)
{
    if (answerCount < WINSOCKFAKE_MAX_ANSWERS)
    {
        struct addrinfo* info = &answerInfos[answerCount];
        (void) FillFromLiteral(literal, &answerAddrs[answerCount], info);
        LinkAnswer(info);
    }
}

void WinsockFake_AddGetAddrInfoAnswerOfFamily(int family)
{
    if (answerCount < WINSOCKFAKE_MAX_ANSWERS)
    {
        struct addrinfo* info = &answerInfos[answerCount];
        answerAddrs[answerCount] = (struct sockaddr_in6) {0};
        *info = (struct addrinfo) {0};
        info->ai_family = family;
        info->ai_addr = (struct sockaddr*) &answerAddrs[answerCount];
        info->ai_addrlen = sizeof(struct sockaddr);
        LinkAnswer(info);
    }
}

void WinsockFake_ForgetGetAddrInfoAnswers(void)
{
    answerCount = 0U;
}

/* freeaddrinfo accessors */

int WinsockFake_FreeAddrInfoCallCount(void)
{
    return freeAddrInfoCallCount;
}

/* Winsock fake functions (UT_PTR_SET injection targets) */

SOCKET WSAAPI WinsockFake_socket(int af, int type, int protocol)
{
    (void) protocol;
    socketCallCount++;
    lastSocketDomain = af;
    lastSocketType = type;
    if (socketFails)
    {
        WSASetLastError(WSAENOBUFS);
        socketFd = INVALID_SOCKET;
    }
    else
    {
        socketFd = (SOCKET) socketCallCount; /* deterministic fake handle */
    }
    return socketFd;
}

int WSAAPI WinsockFake_sendto(SOCKET s, const char* buf, int len, int flags, const struct sockaddr* to, int tolen)
{
    sendtoCallCount++;
    lastSendtoFd = s;
    lastFlags = flags;
    lastAddrLen = tolen;
    if (buf != NULL && len >= 0)
    {
        size_t copySize = (size_t) len < sizeof(lastBufCopy) - 1 ? (size_t) len : sizeof(lastBufCopy) - 1;
        memcpy(lastBufCopy, buf, copySize);
        lastBufCopy[copySize] = '\0';
        lastLen = (size_t) len;
    }
    else
    {
        lastBufCopy[0] = '\0';
        lastLen = 0;
    }
    if (to != NULL && tolen >= (int) sizeof(struct sockaddr_in))
    {
        lastAddr = *(const struct sockaddr_in*) to;
        lastAddr6 = (struct sockaddr_in6) {0};
        if ((lastAddr.sin_family == AF_INET6) && (tolen >= (int) sizeof(struct sockaddr_in6)))
        {
            lastAddr6 = *(const struct sockaddr_in6*) to;
        }
    }
    if (nextSendtoShouldFailWithLastError)
    {
        WSASetLastError(nextSendtoLastError);
        nextSendtoShouldFailWithLastError = false;
        return SOCKET_ERROR;
    }
    return sendtoFails ? SOCKET_ERROR : len;
}

int WSAAPI WinsockFake_connect(SOCKET s, const struct sockaddr* name, int namelen)
{
    connectCallCount++;
    lastConnectFd = s;
    lastConnectAddrLen = namelen;
    if (name != NULL && namelen >= (int) sizeof(struct sockaddr_in))
    {
        lastConnectAddr = *(const struct sockaddr_in*) name;
        lastConnectAddr6 = (struct sockaddr_in6) {0};
        if ((lastConnectAddr.sin_family == AF_INET6) && (namelen >= (int) sizeof(struct sockaddr_in6)))
        {
            lastConnectAddr6 = *(const struct sockaddr_in6*) name;
        }
    }
    if (connectFailWithLastError)
    {
        WSASetLastError(connectLastErrorOnFail);
        return SOCKET_ERROR;
    }
    return connectFails ? SOCKET_ERROR : 0;
}

int WSAAPI WinsockFake_send(SOCKET s, const char* buf, int len, int flags)
{
    lastSendFd = s;
    if (sendCallCount < WINSOCKFAKE_MAX_SEND_CALLS && buf != NULL && len >= 0)
    {
        size_t copySize = (size_t) len < sizeof(sendBufCopy[0]) - 1 ? (size_t) len : sizeof(sendBufCopy[0]) - 1;
        memcpy(sendBufCopy[sendCallCount], buf, copySize);
        sendBufCopy[sendCallCount][copySize] = '\0';
        sendLenCopy[sendCallCount] = (size_t) len;
        sendFlagsCopy[sendCallCount] = flags;
    }
    sendCallCount++;
    if (sendFails)
    {
        return SOCKET_ERROR;
    }
    if (sendReturnOverride)
    {
        return sendReturnValue;
    }
    return len;
}

int WSAAPI WinsockFake_recv(SOCKET s, char* buf, int len, int flags)
{
    recvCallCount++;
    lastRecvFd = s;
    lastRecvBuf = buf;
    lastRecvLen = (size_t) len;
    lastRecvFlags = flags;
    if (nextRecvShouldFailWithLastError)
    {
        WSASetLastError(nextRecvLastError);
        nextRecvShouldFailWithLastError = false;
        return SOCKET_ERROR;
    }
    if (recvReturn < 0)
    {
        WSASetLastError(WSAEWOULDBLOCK);
    }
    return recvReturn;
}

int WSAAPI WinsockFake_setsockopt(SOCKET s, int level, int optname, const char* optval, int optlen)
{
    (void) s;
    if (setSockOptCallCount < WINSOCKFAKE_MAX_SETSOCKOPT_CALLS)
    {
        setSockOptLevels[setSockOptCallCount] = level;
        setSockOptOptnames[setSockOptCallCount] = optname;
        if ((optval != NULL) && (optlen == (int) sizeof(int)))
        {
            int captured = 0;
            memcpy(&captured, optval, sizeof(int));
            setSockOptValues[setSockOptCallCount] = captured;
        }
    }
    setSockOptCallCount++;
    lastSetSockOptLevel = level;
    lastSetSockOptOptname = optname;
    return 0;
}

int WSAAPI WinsockFake_getsockopt(SOCKET s, int level, int optname, char* optval, int* optlen)
{
    (void) s;
    getSockOptCallCount++;
    lastGetSockOptLevel = level;
    lastGetSockOptOptname = optname;
    if ((level == IPPROTO_IP) && (optname == IP_MTU))
    {
        if (ipMtuLookupFails)
        {
            return SOCKET_ERROR;
        }
        if ((optval != NULL) && (optlen != NULL) && (*optlen >= (int) sizeof(int)))
        {
            *(int*) optval = ipMtuValue;
            *optlen = (int) sizeof(int);
        }
        return 0;
    }
    if ((level == IPPROTO_IPV6) && (optname == IPV6_MTU))
    {
        if (ipv6MtuLookupFails)
        {
            return SOCKET_ERROR;
        }
        if ((optval != NULL) && (optlen != NULL) && (*optlen >= (int) sizeof(int)))
        {
            *(int*) optval = ipv6MtuValue;
            *optlen = (int) sizeof(int);
        }
        return 0;
    }
    if ((level == SOL_SOCKET) && (optname == SO_ERROR))
    {
        if (soErrorLookupFails)
        {
            WSASetLastError(WSAENOTSOCK);
            return SOCKET_ERROR;
        }
        if ((optval != NULL) && (optlen != NULL) && (*optlen >= (int) sizeof(int)))
        {
            *(int*) optval = soError;
            *optlen = (int) sizeof(int);
        }
        return 0;
    }
    return 0;
}

int WSAAPI WinsockFake_closesocket(SOCKET s)
{
    closeCallCount++;
    lastClosedFd = s;
    return 0;
}

int WSAAPI
WinsockFake_getaddrinfo(const char* node, const char* service, const struct addrinfo* hints, struct addrinfo** res)
{
    (void) service;
    getAddrInfoCallCount++;
    lastGetAddrInfoSocktype = hints ? hints->ai_socktype : 0;
    lastGetAddrInfoFamily = hints ? hints->ai_family : 0;
    lastGetAddrInfoFlags = hints ? hints->ai_flags : 0;
    SafeString_Copy(lastGetAddrInfoHostname, sizeof(lastGetAddrInfoHostname), node ? node : "");
    if (getAddrInfoFails || ((lastGetAddrInfoFlags & getAddrInfoRefusedFlags) != 0))
    {
        return EAI_FAIL;
    }
    if (node == NULL || res == NULL)
    {
        return EAI_FAIL;
    }
    bool isLiteral = FillFromLiteral(node, &fakeResolvedAddr, &fakeAddrInfo);
    /* As the real call does when it is asked for a literal and given a name. */
    if ((hints != NULL) && ((hints->ai_flags & AI_NUMERICHOST) != 0) && !isLiteral)
    {
        return EAI_NONAME;
    }
    /* As the real call does with an empty name: it answers this machine's own
     * addresses. */
    if (node[0] == '\0')
    {
        (void) FillFromLiteral(WINSOCKFAKE_OWN_ADDRESS, &fakeResolvedAddr, &fakeAddrInfo);
        *res = &fakeAddrInfo;
        return 0;
    }
    if (answerCount > 0U)
    {
        *res = &answerInfos[0];
        return 0;
    }
    if (!isLiteral || ((hints != NULL) && (hints->ai_family == AF_INET) && (fakeAddrInfo.ai_family != AF_INET)))
    {
        return EAI_FAIL;
    }
    *res = &fakeAddrInfo;
    return 0;
}

void WSAAPI WinsockFake_freeaddrinfo(struct addrinfo* res)
{
    (void) res;
    freeAddrInfoCallCount++;
}

int WSAAPI WinsockFake_ioctlsocket(SOCKET s, long cmd, u_long* argp)
{
    ioctlSocketCallCount++;
    lastIoctlSocketFd = s;
    lastIoctlSocketCmd = cmd;
    if (argp != NULL)
    {
        lastIoctlSocketArg = *argp;
        if ((cmd == (long) FIONBIO) && (fionbioCallCount < WINSOCKFAKE_MAX_FIONBIO_CALLS))
        {
            fionbioArgs[fionbioCallCount] = *argp;
        }
    }
    if (cmd == (long) FIONBIO)
    {
        fionbioCallCount++;
    }
    if (ioctlSocketFails)
    {
        WSASetLastError(WSAEINVAL);
    }
    return ioctlSocketFails ? SOCKET_ERROR : 0;
}

int WSAAPI
WinsockFake_select(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds, const struct timeval* timeout)
{
    (void) nfds;
    (void) readfds;
    selectCallCount++;
    if (timeout != NULL)
    {
        lastSelectTimeoutSec = (long) timeout->tv_sec;
        lastSelectTimeoutUsec = (long) timeout->tv_usec;
    }
    if (writefds != NULL && !selectWritable)
    {
        FD_ZERO(writefds);
    }
    if (exceptfds != NULL && !selectError)
    {
        FD_ZERO(exceptfds);
    }
    if (selectReturnOverride)
    {
        if (selectReturnValue == SOCKET_ERROR)
        {
            WSASetLastError(WSAEINTR);
        }
        return selectReturnValue;
    }
    if (selectError)
    {
        /* one fd flagged in exceptfds */
        return 1;
    }
    if (selectWritable)
    {
        /* one fd flagged in writefds */
        return 1;
    }
    return 0;
}

int WSAAPI WinsockFake_WSAGetLastError(void)
{
    return WSAGetLastError();
}
