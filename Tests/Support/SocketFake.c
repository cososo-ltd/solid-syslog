#include "SocketFake.h"
#include "SafeString.h"
#include "SolidSyslogTunables.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#include <sys/time.h>

struct timeval;

enum
{
    /* +1 reserves a null terminator slot so LastBufAsString stays valid
     * even when a full SOLIDSYSLOG_MAX_MESSAGE_SIZE-byte message is sent. */
    SOCKETFAKE_MAX_BUFFER_SIZE = SOLIDSYSLOG_MAX_MESSAGE_SIZE + 1
};

static bool sendtoFails;
static bool nextSendtoShouldFailWithErrno;
static int nextSendtoErrno;
static int sendtoCallCount;
static char lastBufCopy[SOCKETFAKE_MAX_BUFFER_SIZE];
static size_t lastLen;
static int lastFlags;
static struct sockaddr_in lastAddr;
static struct sockaddr_in6 lastAddr6;
static socklen_t lastAddrLen;
static int lastSendtoFd;

static int ipMtuValue;
static bool ipMtuLookupFails;
static int ipv6MtuValue;
static bool ipv6MtuLookupFails;
static int getSockOptCallCount;
static int lastGetSockOptLevel;
static int lastGetSockOptOptname;
static int soErrorValue;
static bool soErrorLookupFails;

static int fcntlCallCount;
static int lastFcntlCmd;
static int lastFcntlSetFlags;
static int fcntlGetFlReturn;
static bool fcntlSetFlFails;

static int selectCallCount;
static bool selectReady;
static bool selectError;
static bool selectReturnOverride;
static int selectReturnValue;
static long lastSelectTimeoutSec;
static long lastSelectTimeoutUsec;

static bool nextConnectShouldFailWithErrno;
static int nextConnectErrno;

static bool nextRecvShouldFailWithErrno;
static int nextRecvErrno;

static bool socketFails;
static int socketCallCount;
static int socketFd;
static int lastSocketDomain;
static int lastSocketType;

enum
{
    SOCKETFAKE_MAX_SEND_CALLS = 8
};

static bool sendFails;
static int sendFailOnCall;
static int sendCallCount;
static bool sendReturnOverride;
static ssize_t sendReturnValue;
static bool nextSendShouldFailWithErrno;
static int nextSendErrno;
static char sendBufCopy[SOCKETFAKE_MAX_SEND_CALLS][SOCKETFAKE_MAX_BUFFER_SIZE];
static size_t sendLenCopy[SOCKETFAKE_MAX_SEND_CALLS];
static int sendFlagsCopy[SOCKETFAKE_MAX_SEND_CALLS];
static int lastSendFd;

static bool connectFails;
static int connectCallCount;
static int lastConnectFd;
static struct sockaddr_in lastConnectAddr;
static struct sockaddr_in6 lastConnectAddr6;
static socklen_t lastConnectAddrLen;
static char lastConnectAddrString[INET6_ADDRSTRLEN];

enum
{
    SOCKETFAKE_MAX_SETSOCKOPT_CALLS = 16
};

static int setSockOptCallCount;
static int lastSetSockOptLevel;
static int lastSetSockOptOptname;
static int setSockOptLevels[SOCKETFAKE_MAX_SETSOCKOPT_CALLS];
static int setSockOptOptnames[SOCKETFAKE_MAX_SETSOCKOPT_CALLS];
static int setSockOptValues[SOCKETFAKE_MAX_SETSOCKOPT_CALLS];

static int closeCallCount;
static int lastClosedFd;
static int nextCloseErrno;

static int recvCallCount;
static ssize_t recvReturn;
static int lastRecvFd;
static const void* lastRecvBuf;
static size_t lastRecvLen;
static int lastRecvFlags;

static char lastAddrString[INET6_ADDRSTRLEN];

static bool getAddrInfoFails;
static int getAddrInfoCallCount;
static char lastGetAddrInfoHostname[256];
static int lastGetAddrInfoSocktype;
static int lastGetAddrInfoFamily;
static int lastGetAddrInfoFlags;
static struct sockaddr_in fakeResolvedAddr;
static struct addrinfo fakeAddrInfo;

enum
{
    SOCKETFAKE_MAX_ANSWERS = 4
};

static struct sockaddr_in6 answerAddrs[SOCKETFAKE_MAX_ANSWERS];
static struct addrinfo answerInfos[SOCKETFAKE_MAX_ANSWERS];
static size_t answerCount;
static struct sockaddr_in6 literalAnswerAddr;
static struct addrinfo literalAnswerInfo;
static int freeAddrInfoCallCount;

enum
{
    SOCKETFAKE_MAX_PATH = sizeof(((struct sockaddr_un*) 0)->sun_path),
    SOCKETFAKE_CALL_LOG_SIZE = 256
};

static char lastConnectPath[SOCKETFAKE_MAX_PATH];
static char lastSendtoPath[SOCKETFAKE_MAX_PATH];
static int nextBindErrno;
static int bindCallCount;
static int lastBindFd;
static char lastBindPath[SOCKETFAKE_MAX_PATH];
static int nextUnlinkErrno;
static int unlinkCallCount;
static bool unlinkRemovesFiles;
static int nextLstatErrno;
static enum SocketFakePathHolds pathHolds;
static bool bindMakesAFile;
static unsigned long fileDevice;
static unsigned long fileInode;
static char lastUnlinkPath[SOCKETFAKE_MAX_PATH];
static int nextFchmodErrno;
static int fchmodCallCount;
static int lastFchmodFd;
static unsigned int lastFchmodMode;
static int nextChmodErrno;
static int chmodCallCount;
static char lastChmodPath[SOCKETFAKE_MAX_PATH];
static unsigned int lastChmodMode;
static char callLog[SOCKETFAKE_CALL_LOG_SIZE];
static char recvData[SOCKETFAKE_MAX_BUFFER_SIZE];
static size_t recvDataLength;
static bool recvDataIsWaiting;

static void LogCall(const char* name)
{
    size_t used = strlen(callLog);
    size_t length = strlen(name);
    if ((used + length + 2U) <= sizeof(callLog))
    {
        if (used > 0U)
        {
            callLog[used] = ' ';
            used++;
        }
        memcpy(&callLog[used], name, length + 1U);
    }
}

/* Answers -1 with the errno a test asked for, once; 0 otherwise. */
static int ResultOf(int* nextErrno)
{
    int result = 0;
    if (*nextErrno != 0)
    {
        errno = *nextErrno;
        *nextErrno = 0;
        result = -1;
    }
    return result;
}

void SocketFake_Reset(void)
{
    lastConnectPath[0] = '\0';
    lastSendtoPath[0] = '\0';
    nextBindErrno = 0;
    bindCallCount = 0;
    lastBindFd = -1;
    lastBindPath[0] = '\0';
    nextUnlinkErrno = 0;
    unlinkCallCount = 0;
    unlinkRemovesFiles = false;
    nextLstatErrno = 0;
    pathHolds = SOCKETFAKE_PATH_HOLDS_NOTHING;
    bindMakesAFile = true;
    fileDevice = 1UL;
    fileInode = 1UL;
    lastUnlinkPath[0] = '\0';
    nextFchmodErrno = 0;
    fchmodCallCount = 0;
    lastFchmodFd = -1;
    lastFchmodMode = 0U;
    nextChmodErrno = 0;
    chmodCallCount = 0;
    lastChmodPath[0] = '\0';
    lastChmodMode = 0U;
    callLog[0] = '\0';
    recvDataLength = 0U;
    recvDataIsWaiting = false;
    /* Reset errno so a stale value from a prior test (notably EINTR set via
     * FailNextSendWithErrno) cannot leak into the next test's retry loop. */
    errno = 0;
    sendtoFails = false;
    nextSendtoShouldFailWithErrno = false;
    nextSendtoErrno = 0;
    sendtoCallCount = 0;
    lastBufCopy[0] = '\0';
    lastLen = 0;
    lastFlags = 0;
    lastAddr = (struct sockaddr_in) {0};
    lastAddr6 = (struct sockaddr_in6) {0};
    lastAddrLen = 0;
    lastSendtoFd = -1;
    sendFails = false;
    sendFailOnCall = -1;
    sendCallCount = 0;
    sendReturnOverride = false;
    sendReturnValue = 0;
    nextSendShouldFailWithErrno = false;
    nextSendErrno = 0;
    for (int i = 0; i < SOCKETFAKE_MAX_SEND_CALLS; i++)
    {
        sendBufCopy[i][0] = '\0';
        sendLenCopy[i] = 0;
        sendFlagsCopy[i] = 0;
    }
    lastSendFd = -1;
    connectFails = false;
    connectCallCount = 0;
    lastConnectFd = -1;
    lastConnectAddr = (struct sockaddr_in) {0};
    lastConnectAddr6 = (struct sockaddr_in6) {0};
    lastConnectAddrLen = 0;
    lastConnectAddrString[0] = '\0';
    setSockOptCallCount = 0;
    lastSetSockOptLevel = 0;
    lastSetSockOptOptname = 0;
    for (int i = 0; i < SOCKETFAKE_MAX_SETSOCKOPT_CALLS; i++)
    {
        setSockOptLevels[i] = 0;
        setSockOptOptnames[i] = 0;
        setSockOptValues[i] = 0;
    }
    getSockOptCallCount = 0;
    lastGetSockOptLevel = 0;
    lastGetSockOptOptname = 0;
    ipMtuValue = 0;
    ipMtuLookupFails = false;
    ipv6MtuValue = 0;
    ipv6MtuLookupFails = false;
    soErrorValue = 0;
    soErrorLookupFails = false;

    fcntlCallCount = 0;
    lastFcntlCmd = 0;
    lastFcntlSetFlags = 0;
    fcntlGetFlReturn = 0;
    fcntlSetFlFails = false;

    selectCallCount = 0;
    selectReady = true;
    selectError = false;
    selectReturnOverride = false;
    selectReturnValue = 0;
    lastSelectTimeoutSec = 0;
    lastSelectTimeoutUsec = 0;

    nextConnectShouldFailWithErrno = false;
    nextConnectErrno = 0;

    nextRecvShouldFailWithErrno = false;
    nextRecvErrno = 0;
    socketFails = false;
    socketCallCount = 0;
    socketFd = -1;
    lastSocketDomain = 0;
    lastSocketType = 0;
    closeCallCount = 0;
    lastClosedFd = -1;
    nextCloseErrno = 0;
    recvCallCount = 0;
    recvReturn = -1;
    lastRecvFd = -1;
    lastRecvBuf = NULL;
    lastRecvLen = 0;
    lastRecvFlags = 0;
    lastAddrString[0] = '\0';

    getAddrInfoFails = false;
    getAddrInfoCallCount = 0;
    lastGetAddrInfoHostname[0] = '\0';
    lastGetAddrInfoSocktype = 0;
    lastGetAddrInfoFamily = 0;
    lastGetAddrInfoFlags = 0;
    answerCount = 0U;
    freeAddrInfoCallCount = 0;
    fakeResolvedAddr = (struct sockaddr_in) {0};
    fakeResolvedAddr.sin_family = AF_INET;
    fakeAddrInfo = (struct addrinfo) {0};
    fakeAddrInfo.ai_family = AF_INET;
    fakeAddrInfo.ai_addr = (struct sockaddr*) &fakeResolvedAddr;
    fakeAddrInfo.ai_addrlen = sizeof(fakeResolvedAddr);
}

void SocketFake_SetSendtoFails(bool fails)
{
    sendtoFails = fails;
}

void SocketFake_FailNextSendtoWithErrno(int errnoValue)
{
    nextSendtoShouldFailWithErrno = true;
    nextSendtoErrno = errnoValue;
}

void SocketFake_SetIpMtu(int mtu)
{
    ipMtuValue = mtu;
}

void SocketFake_SetIpv6Mtu(int mtu)
{
    ipv6MtuValue = mtu;
}

void SocketFake_SetIpv6MtuLookupFails(bool fails)
{
    ipv6MtuLookupFails = fails;
}

void SocketFake_SetSoError(int err)
{
    soErrorValue = err;
}

void SocketFake_SetSoErrorLookupFails(bool fails)
{
    soErrorLookupFails = fails;
}

int SocketFake_LastGetSockOptLevel(void)
{
    return lastGetSockOptLevel;
}

int SocketFake_LastGetSockOptOptname(void)
{
    return lastGetSockOptOptname;
}

void SocketFake_SetConnectFailsWithErrno(int errnoValue)
{
    nextConnectShouldFailWithErrno = true;
    nextConnectErrno = errnoValue;
}

void SocketFake_SetFcntlSetFlFails(bool fails)
{
    fcntlSetFlFails = fails;
}

void SocketFake_SetFcntlGetFlReturn(int flags)
{
    fcntlGetFlReturn = flags;
}

int SocketFake_FcntlCallCount(void)
{
    return fcntlCallCount;
}

int SocketFake_LastFcntlCmd(void)
{
    return lastFcntlCmd;
}

int SocketFake_LastFcntlSetFlags(void)
{
    return lastFcntlSetFlags;
}

bool SocketFake_FcntlSetFlSetNonBlocking(void)
{
    return (lastFcntlSetFlags & O_NONBLOCK) != 0;
}

void SocketFake_SetSelectWritable(bool ready)
{
    selectReady = ready;
}

void SocketFake_SetSelectError(bool hasError)
{
    selectError = hasError;
}

void SocketFake_SetSelectReturn(int value)
{
    selectReturnOverride = true;
    selectReturnValue = value;
}

int SocketFake_SelectCallCount(void)
{
    return selectCallCount;
}

long SocketFake_LastSelectTimeoutSec(void)
{
    return lastSelectTimeoutSec;
}

long SocketFake_LastSelectTimeoutUsec(void)
{
    return lastSelectTimeoutUsec;
}

void SocketFake_FailNextRecvWithErrno(int errnoValue)
{
    nextRecvShouldFailWithErrno = true;
    nextRecvErrno = errnoValue;
}

void SocketFake_SetIpMtuLookupFails(bool fails)
{
    ipMtuLookupFails = fails;
}

int SocketFake_GetSockOptCallCount(void)
{
    return getSockOptCallCount;
}

/* sendto accessors */

int SocketFake_SendtoCallCount(void)
{
    return sendtoCallCount;
}

const void* SocketFake_LastBuf(void)
{
    return lastBufCopy;
}

const char* SocketFake_LastBufAsString(void)
{
    return lastBufCopy;
}

size_t SocketFake_LastLen(void)
{
    return lastLen;
}

int SocketFake_LastFlags(void)
{
    return lastFlags;
}

int SocketFake_LastAddrFamily(void)
{
    return lastAddr.sin_family;
}

int SocketFake_LastPort(void)
{
    return (lastAddr.sin_family == AF_INET6) ? ntohs(lastAddr6.sin6_port) : ntohs(lastAddr.sin_port);
}

const char* SocketFake_LastAddrAsString(void)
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

unsigned int SocketFake_LastAddrScopeId(void)
{
    return lastAddr6.sin6_scope_id;
}

socklen_t SocketFake_LastAddrLen(void)
{
    return lastAddrLen;
}

int SocketFake_LastSendtoFd(void)
{
    return lastSendtoFd;
}

/* socket configuration */

void SocketFake_SetSocketFails(bool fails)
{
    socketFails = fails;
}

/* socket accessors */

int SocketFake_SocketCallCount(void)
{
    return socketCallCount;
}

int SocketFake_SocketFd(void)
{
    return socketFd;
}

int SocketFake_SocketDomain(void)
{
    return lastSocketDomain;
}

int SocketFake_SocketType(void)
{
    return lastSocketType;
}

/* send configuration */

void SocketFake_SetSendFails(bool fails)
{
    sendFails = fails;
}

void SocketFake_FailSendOnCall(int callNumber)
{
    sendFailOnCall = callNumber;
}

void SocketFake_SetSendReturn(ssize_t value)
{
    sendReturnOverride = true;
    sendReturnValue = value;
}

void SocketFake_FailNextSendWithErrno(int errnoValue)
{
    nextSendShouldFailWithErrno = true;
    nextSendErrno = errnoValue;
}

/* send accessors */

int SocketFake_SendCallCount(void)
{
    return sendCallCount;
}

const char* SocketFake_SendBufAsString(int callIndex)
{
    if (callIndex < 0 || callIndex >= SOCKETFAKE_MAX_SEND_CALLS)
    {
        return "";
    }
    return sendBufCopy[callIndex];
}

size_t SocketFake_SendLen(int callIndex)
{
    if (callIndex < 0 || callIndex >= SOCKETFAKE_MAX_SEND_CALLS)
    {
        return 0;
    }
    return sendLenCopy[callIndex];
}

int SocketFake_LastSendFd(void)
{
    return lastSendFd;
}

int SocketFake_SendFlags(int callIndex)
{
    if (callIndex < 0 || callIndex >= SOCKETFAKE_MAX_SEND_CALLS)
    {
        return 0;
    }
    return sendFlagsCopy[callIndex];
}

/* connect configuration */

void SocketFake_SetConnectFails(bool fails)
{
    connectFails = fails;
}

/* connect accessors */

int SocketFake_ConnectCallCount(void)
{
    return connectCallCount;
}

int SocketFake_LastConnectFd(void)
{
    return lastConnectFd;
}

int SocketFake_LastConnectPort(void)
{
    return (lastConnectAddr.sin_family == AF_INET6) ? ntohs(lastConnectAddr6.sin6_port)
                                                    : ntohs(lastConnectAddr.sin_port);
}

const char* SocketFake_LastConnectAddrAsString(void)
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

int SocketFake_LastConnectAddrFamily(void)
{
    return lastConnectAddr.sin_family;
}

socklen_t SocketFake_LastConnectAddrLen(void)
{
    return lastConnectAddrLen;
}

unsigned int SocketFake_LastConnectScopeId(void)
{
    return lastConnectAddr6.sin6_scope_id;
}

/* setsockopt accessors */

int SocketFake_SetSockOptCallCount(void)
{
    return setSockOptCallCount;
}

int SocketFake_LastSetSockOptLevel(void)
{
    return lastSetSockOptLevel;
}

int SocketFake_LastSetSockOptOptname(void)
{
    return lastSetSockOptOptname;
}

bool SocketFake_HasSetSockOpt(int level, int optname)
{
    int recorded =
        setSockOptCallCount < SOCKETFAKE_MAX_SETSOCKOPT_CALLS ? setSockOptCallCount : SOCKETFAKE_MAX_SETSOCKOPT_CALLS;
    for (int i = 0; i < recorded; i++)
    {
        if (setSockOptLevels[i] == level && setSockOptOptnames[i] == optname)
        {
            return true;
        }
    }
    return false;
}

int SocketFake_LastSetSockOptValue(int level, int optname)
{
    int recorded =
        setSockOptCallCount < SOCKETFAKE_MAX_SETSOCKOPT_CALLS ? setSockOptCallCount : SOCKETFAKE_MAX_SETSOCKOPT_CALLS;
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

/* close accessors */

int SocketFake_CloseCallCount(void)
{
    return closeCallCount;
}

int SocketFake_LastClosedFd(void)
{
    return lastClosedFd;
}

/* recv configuration */

void SocketFake_SetRecvReturn(ssize_t value)
{
    recvReturn = value;
}

/* recv accessors */

int SocketFake_RecvCallCount(void)
{
    return recvCallCount;
}

int SocketFake_LastRecvFd(void)
{
    return lastRecvFd;
}

const void* SocketFake_LastRecvBuf(void)
{
    return lastRecvBuf;
}

size_t SocketFake_LastRecvLen(void)
{
    return lastRecvLen;
}

int SocketFake_LastRecvFlags(void)
{
    return lastRecvFlags;
}

/* getaddrinfo configuration */

void SocketFake_SetGetAddrInfoFails(bool fails)
{
    getAddrInfoFails = fails;
}

/* getaddrinfo accessors */

int SocketFake_GetAddrInfoCallCount(void)
{
    return getAddrInfoCallCount;
}

const char* SocketFake_LastGetAddrInfoHostname(void)
{
    return lastGetAddrInfoHostname;
}

int SocketFake_LastGetAddrInfoSocktype(void)
{
    return lastGetAddrInfoSocktype;
}

int SocketFake_LastGetAddrInfoFamily(void)
{
    return lastGetAddrInfoFamily;
}

int SocketFake_LastGetAddrInfoFlags(void)
{
    return lastGetAddrInfoFlags;
}

void SocketFake_AddGetAddrInfoAnswerOfFamily(int family)
{
    if (answerCount < SOCKETFAKE_MAX_ANSWERS)
    {
        struct addrinfo* info = &answerInfos[answerCount];
        answerAddrs[answerCount] = (struct sockaddr_in6) {0};
        *info = (struct addrinfo) {0};
        info->ai_family = family;
        info->ai_addr = (struct sockaddr*) &answerAddrs[answerCount];
        info->ai_addrlen = sizeof(struct sockaddr);
        if (answerCount > 0U)
        {
            answerInfos[answerCount - 1U].ai_next = info;
        }
        answerCount++;
    }
}

/* An answer as getaddrinfo gives one for a literal: in the literal's own
 * family, and for a zoned IPv6 literal with the zone as its scope. */
static void FillAnswerFromLiteral(struct sockaddr_in6* slot, struct addrinfo* info, const char* literal)
{
    *slot = (struct sockaddr_in6) {0};
    *info = (struct addrinfo) {0};
    info->ai_addr = (struct sockaddr*) slot;
    if (strchr(literal, ':') != NULL)
    {
        char address[INET6_ADDRSTRLEN];
        SafeString_Copy(address, sizeof(address), literal);
        char* zone = strchr(address, '%');
        if (zone != NULL)
        {
            *zone = '\0';
            slot->sin6_scope_id = (uint32_t) strtoul(zone + 1, NULL, 10);
        }
        slot->sin6_family = AF_INET6;
        inet_pton(AF_INET6, address, &slot->sin6_addr);
        info->ai_family = AF_INET6;
        info->ai_addrlen = sizeof(struct sockaddr_in6);
    }
    else
    {
        struct sockaddr_in* sin = (struct sockaddr_in*) slot;
        sin->sin_family = AF_INET;
        inet_pton(AF_INET, literal, &sin->sin_addr);
        info->ai_family = AF_INET;
        info->ai_addrlen = sizeof(struct sockaddr_in);
    }
}

void SocketFake_AddGetAddrInfoAnswer(const char* literal)
{
    if (answerCount < SOCKETFAKE_MAX_ANSWERS)
    {
        struct addrinfo* info = &answerInfos[answerCount];
        FillAnswerFromLiteral(&answerAddrs[answerCount], info, literal);
        if (answerCount > 0U)
        {
            answerInfos[answerCount - 1U].ai_next = info;
        }
        answerCount++;
    }
}

void SocketFake_ForgetGetAddrInfoAnswers(void)
{
    answerCount = 0U;
}

/* freeaddrinfo accessors */

int SocketFake_FreeAddrInfoCallCount(void)
{
    return freeAddrInfoCallCount;
}

/* POSIX strong-symbol fakes */

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- POSIX API; signature is fixed
int socket(int domain, int type, int protocol)
{
    (void) protocol;
    LogCall("socket");
    socketCallCount++;
    lastSocketDomain = domain;
    lastSocketType = type;
    if (socketFails)
    {
        errno = ENFILE;
        socketFd = -1;
    }
    else
    {
        socketFd = socketCallCount; /* deterministic fake fd */
    }
    return socketFd;
}

// clang-format off
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name,bugprone-easily-swappable-parameters) -- POSIX API; parameter names differ from glibc internal names
ssize_t sendto(int sockfd, const void* buf, size_t len, int flags, const struct sockaddr* dest_addr, socklen_t addrlen)
// clang-format on
{
    sendtoCallCount++;
    lastSendtoFd = sockfd;
    size_t copySize = len < sizeof(lastBufCopy) - 1 ? len : sizeof(lastBufCopy) - 1;
    memcpy(lastBufCopy, buf, copySize);
    lastBufCopy[copySize] = '\0';
    lastLen = len;
    lastFlags = flags;
    lastAddr = *(const struct sockaddr_in*) dest_addr;
    lastAddr6 = (struct sockaddr_in6) {0};
    if (dest_addr->sa_family == AF_INET6)
    {
        lastAddr6 = *(const struct sockaddr_in6*) dest_addr;
    }
    lastAddrLen = addrlen;
    lastSendtoPath[0] = '\0';
    if (dest_addr->sa_family == AF_UNIX)
    {
        SafeString_Copy(lastSendtoPath, sizeof(lastSendtoPath), ((const struct sockaddr_un*) dest_addr)->sun_path);
    }
    if (nextSendtoShouldFailWithErrno)
    {
        errno = nextSendtoErrno;
        nextSendtoShouldFailWithErrno = false;
        return (ssize_t) -1;
    }
    if (sendtoFails)
    {
        /* Set a deterministic errno so a stale value (notably EMSGSIZE
         * left by a prior FailNextSendtoWithErrno call) cannot leak
         * into the production code's error-classification logic. */
        errno = EIO;
        return (ssize_t) -1;
    }
    return (ssize_t) len;
}

// clang-format off
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name,bugprone-easily-swappable-parameters) -- POSIX API; parameter names differ from glibc internal names
int getsockopt(int sockfd, int level, int optname, void* optval, socklen_t* optlen)
// clang-format on
{
    (void) sockfd;
    getSockOptCallCount++;
    lastGetSockOptLevel = level;
    lastGetSockOptOptname = optname;
    if ((level == IPPROTO_IP) && (optname == IP_MTU))
    {
        if (ipMtuLookupFails)
        {
            return -1;
        }
        if ((optval != NULL) && (optlen != NULL) && (*optlen >= sizeof(int)))
        {
            *(int*) optval = ipMtuValue;
            *optlen = sizeof(int);
        }
        return 0;
    }
    if ((level == IPPROTO_IPV6) && (optname == IPV6_MTU))
    {
        if (ipv6MtuLookupFails)
        {
            return -1;
        }
        if ((optval != NULL) && (optlen != NULL) && (*optlen >= sizeof(int)))
        {
            *(int*) optval = ipv6MtuValue;
            *optlen = sizeof(int);
        }
        return 0;
    }
    if ((level == SOL_SOCKET) && (optname == SO_ERROR))
    {
        if (soErrorLookupFails)
        {
            errno = ENOTSOCK;
            return -1;
        }
        if ((optval != NULL) && (optlen != NULL) && (*optlen >= sizeof(int)))
        {
            *(int*) optval = soErrorValue;
            *optlen = sizeof(int);
        }
        return 0;
    }
    return 0;
}

// clang-format off
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name,bugprone-easily-swappable-parameters) -- POSIX API; parameter names differ from glibc internal names
ssize_t send(int sockfd, const void* buf, size_t len, int flags)
// clang-format on
{
    lastSendFd = sockfd;
    if (sendCallCount < SOCKETFAKE_MAX_SEND_CALLS)
    {
        size_t copySize = len < sizeof(sendBufCopy[0]) - 1 ? len : sizeof(sendBufCopy[0]) - 1;
        memcpy(sendBufCopy[sendCallCount], buf, copySize);
        sendBufCopy[sendCallCount][copySize] = '\0';
        sendLenCopy[sendCallCount] = len;
        sendFlagsCopy[sendCallCount] = flags;
    }
    bool failThisCall = sendFails || (sendFailOnCall == sendCallCount);
    sendCallCount++;
    if (nextSendShouldFailWithErrno)
    {
        errno = nextSendErrno;
        nextSendShouldFailWithErrno = false;
        return (ssize_t) -1;
    }
    if (failThisCall)
    {
        /* Set a non-retryable errno so the production EINTR-retry loop
         * cannot wedge if errno happened to be EINTR from a prior test. */
        errno = EIO;
        return (ssize_t) -1;
    }
    if (sendReturnOverride)
    {
        return sendReturnValue;
    }
    return (ssize_t) len;
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name) -- POSIX API; parameter names differ from glibc internal names
int connect(int sockfd, const struct sockaddr* addr, socklen_t addrlen)
{
    connectCallCount++;
    lastConnectFd = sockfd;
    lastConnectAddr = *(const struct sockaddr_in*) addr;
    lastConnectAddr6 = (struct sockaddr_in6) {0};
    if (addr->sa_family == AF_INET6)
    {
        lastConnectAddr6 = *(const struct sockaddr_in6*) addr;
    }
    lastConnectAddrLen = addrlen;
    lastConnectPath[0] = '\0';
    if (addr->sa_family == AF_UNIX)
    {
        SafeString_Copy(lastConnectPath, sizeof(lastConnectPath), ((const struct sockaddr_un*) addr)->sun_path);
    }
    if (nextConnectShouldFailWithErrno)
    {
        errno = nextConnectErrno;
        nextConnectShouldFailWithErrno = false;
        return -1;
    }
    return connectFails ? -1 : 0;
}

// clang-format off
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name,bugprone-easily-swappable-parameters) -- POSIX API; parameter names differ from glibc internal names
int setsockopt(int sockfd, int level, int optname, const void* optval, socklen_t optlen)
// clang-format on
{
    (void) sockfd;
    if (setSockOptCallCount < SOCKETFAKE_MAX_SETSOCKOPT_CALLS)
    {
        setSockOptLevels[setSockOptCallCount] = level;
        setSockOptOptnames[setSockOptCallCount] = optname;
        if ((optval != NULL) && (optlen == sizeof(int)))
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

int close(int fd)
{
    LogCall("close");
    closeCallCount++;
    lastClosedFd = fd;
    int result = 0;
    if (nextCloseErrno != 0)
    {
        errno = nextCloseErrno;
        nextCloseErrno = 0;
        result = -1;
    }
    return result;
}

void SocketFake_FailNextCloseWithErrno(int errnoValue)
{
    nextCloseErrno = errnoValue;
}

// clang-format off
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name,bugprone-easily-swappable-parameters) -- POSIX API; names differ from glibc internal names
ssize_t recv(int sockfd, void* buf, size_t len, int flags)
// clang-format on
{
    recvCallCount++;
    lastRecvFd = sockfd;
    lastRecvBuf = buf;
    lastRecvLen = len;
    lastRecvFlags = flags;
    if (nextRecvShouldFailWithErrno)
    {
        errno = nextRecvErrno;
        nextRecvShouldFailWithErrno = false;
        return (ssize_t) -1;
    }
    if (recvDataIsWaiting)
    {
        size_t given = (recvDataLength < len) ? recvDataLength : len;
        memcpy(buf, recvData, given);
        recvDataIsWaiting = false;
        return (ssize_t) given;
    }
    if (recvReturn < 0)
    {
        errno = EAGAIN;
    }
    return recvReturn;
}

void SocketFake_SetRecvData(const void* data, size_t length)
{
    recvDataLength = (length < sizeof(recvData)) ? length : sizeof(recvData);
    memcpy(recvData, data, recvDataLength);
    recvDataIsWaiting = true;
}

const char* SocketFake_LastConnectPath(void)
{
    return lastConnectPath;
}

const char* SocketFake_LastSendtoPath(void)
{
    return lastSendtoPath;
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name) -- POSIX API; parameter names differ from glibc internal names
int bind(int sockfd, const struct sockaddr* addr, socklen_t addrlen)
{
    (void) addrlen;
    LogCall("bind");
    bindCallCount++;
    lastBindFd = sockfd;
    lastBindPath[0] = '\0';
    if (addr->sa_family == AF_UNIX)
    {
        SafeString_Copy(lastBindPath, sizeof(lastBindPath), ((const struct sockaddr_un*) addr)->sun_path);
    }
    int result = ResultOf(&nextBindErrno);
    if ((result == 0) && bindMakesAFile)
    {
        pathHolds = SOCKETFAKE_PATH_HOLDS_A_SOCKET;
    }
    return result;
}

void SocketFake_BindMakesNoFile(void)
{
    bindMakesAFile = false;
}

void SocketFake_FailNextBindWithErrno(int errnoValue)
{
    nextBindErrno = errnoValue;
}

int SocketFake_BindCallCount(void)
{
    return bindCallCount;
}

int SocketFake_LastBindFd(void)
{
    return lastBindFd;
}

const char* SocketFake_LastBindPath(void)
{
    return lastBindPath;
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name) -- POSIX API; parameter names differ from glibc internal names
int unlink(const char* pathname)
{
    LogCall("unlink");
    unlinkCallCount++;
    SafeString_Copy(lastUnlinkPath, sizeof(lastUnlinkPath), pathname);
    int result = ResultOf(&nextUnlinkErrno);
    if (result == 0)
    {
        pathHolds = SOCKETFAKE_PATH_HOLDS_NOTHING;
        if (unlinkRemovesFiles)
        {
            /* The real removal, by another name. */
            result = unlinkat(AT_FDCWD, pathname, 0);
        }
    }
    return result;
}

void SocketFake_UnlinkRemovesFiles(void)
{
    unlinkRemovesFiles = true;
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name) -- POSIX API; parameter names differ from glibc internal names
int lstat(const char* pathname, struct stat* statbuf)
{
    (void) pathname;
    int result = ResultOf(&nextLstatErrno);
    if (result != 0)
    {
        /* Asked to fail, and errno says how. */
    }
    else if (pathHolds == SOCKETFAKE_PATH_HOLDS_NOTHING)
    {
        errno = ENOENT;
        result = -1;
    }
    else
    {
        memset(statbuf, 0, sizeof(*statbuf));
        statbuf->st_mode = (pathHolds == SOCKETFAKE_PATH_HOLDS_A_SOCKET) ? S_IFSOCK : S_IFREG;
        statbuf->st_dev = (dev_t) fileDevice;
        statbuf->st_ino = (ino_t) fileInode;
    }
    return result;
}

void SocketFake_FailNextLstatWithErrno(int errnoValue)
{
    nextLstatErrno = errnoValue;
}

void SocketFake_SetPathHolds(enum SocketFakePathHolds holds)
{
    pathHolds = holds;
}

void SocketFake_SetFileIdentity(unsigned long device, unsigned long inode)
{
    fileDevice = device;
    fileInode = inode;
}

void SocketFake_FailNextUnlinkWithErrno(int errnoValue)
{
    nextUnlinkErrno = errnoValue;
}

int SocketFake_UnlinkCallCount(void)
{
    return unlinkCallCount;
}

const char* SocketFake_LastUnlinkPath(void)
{
    return lastUnlinkPath;
}

int fchmod(int fd, mode_t mode)
{
    LogCall("fchmod");
    fchmodCallCount++;
    lastFchmodFd = fd;
    lastFchmodMode = (unsigned int) mode;
    return ResultOf(&nextFchmodErrno);
}

void SocketFake_FailNextFchmodWithErrno(int errnoValue)
{
    nextFchmodErrno = errnoValue;
}

int SocketFake_FchmodCallCount(void)
{
    return fchmodCallCount;
}

int SocketFake_LastFchmodFd(void)
{
    return lastFchmodFd;
}

unsigned int SocketFake_LastFchmodMode(void)
{
    return lastFchmodMode;
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name) -- POSIX API; parameter names differ from glibc internal names
int chmod(const char* pathname, mode_t mode)
{
    LogCall("chmod");
    chmodCallCount++;
    SafeString_Copy(lastChmodPath, sizeof(lastChmodPath), pathname);
    lastChmodMode = (unsigned int) mode;
    return ResultOf(&nextChmodErrno);
}

void SocketFake_FailNextChmodWithErrno(int errnoValue)
{
    nextChmodErrno = errnoValue;
}

int SocketFake_ChmodCallCount(void)
{
    return chmodCallCount;
}

const char* SocketFake_LastChmodPath(void)
{
    return lastChmodPath;
}

unsigned int SocketFake_LastChmodMode(void)
{
    return lastChmodMode;
}

const char* SocketFake_CallLog(void)
{
    return callLog;
}

/* fcntl is variadic in glibc; its third argument is an int when cmd is F_GETFL/
 * F_SETFL (the only commands the production code uses). */
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name,bugprone-easily-swappable-parameters) -- POSIX API; signature fixed by libc
int fcntl(int fd, int cmd, ...)
{
    (void) fd;
    fcntlCallCount++;
    lastFcntlCmd = cmd;
    if (cmd == F_GETFL)
    {
        if (fcntlGetFlReturn < 0)
        {
            errno = EINVAL;
        }
        return fcntlGetFlReturn;
    }
    if (cmd == F_SETFL)
    {
        va_list ap;
        va_start(ap, cmd);
        lastFcntlSetFlags = va_arg(ap, int);
        va_end(ap);
        if (fcntlSetFlFails)
        {
            errno = EINVAL;
        }
        return fcntlSetFlFails ? -1 : 0;
    }
    return 0;
}

static int SocketFake_SelectResult(void);

// clang-format off
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name,bugprone-easily-swappable-parameters) -- POSIX API
// cppcheck-suppress constParameterPointer -- the signature is POSIX's, which this fakes.
int select(int nfds, fd_set* readfds, fd_set* writefds, fd_set* exceptfds, struct timeval* timeout)
// clang-format on
{
    (void) nfds;
    (void) readfds;
    selectCallCount++;
    if (timeout != NULL)
    {
        lastSelectTimeoutSec = timeout->tv_sec;
        lastSelectTimeoutUsec = timeout->tv_usec;
    }
    if (writefds != NULL)
    {
        if (selectReady)
        {
            FD_SET(nfds - 1, writefds);
        }
        else
        {
            FD_ZERO(writefds);
        }
    }
    if (exceptfds != NULL)
    {
        if (selectError)
        {
            FD_SET(nfds - 1, exceptfds);
        }
        else
        {
            FD_ZERO(exceptfds);
        }
    }
    return SocketFake_SelectResult();
}

/* The value select answers: the override when one is set, which leaves errno
   EINTR when it is a failure, else one ready descriptor or none. */
static int SocketFake_SelectResult(void)
{
    int result = selectReady ? 1 : 0;
    if (selectReturnOverride)
    {
        result = selectReturnValue;
        if (result < 0)
        {
            errno = EINTR;
        }
    }
    return result;
}

/* A literal of either family, an IPv6 one with or without a zone after it. */
static bool IsNumericHost(const char* node)
{
    char address[INET6_ADDRSTRLEN];
    unsigned char parsed[sizeof(struct in6_addr)];
    SafeString_Copy(address, sizeof(address), (node != NULL) ? node : "");
    char* zone = strchr(address, '%');
    if (zone != NULL)
    {
        *zone = '\0';
    }
    return (inet_pton(AF_INET, address, parsed) == 1) || (inet_pton(AF_INET6, address, parsed) == 1);
}

// clang-format off
// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name,bugprone-easily-swappable-parameters) -- POSIX API; parameter names differ from glibc internal names
int getaddrinfo(const char* node, const char* service, const struct addrinfo* hints, struct addrinfo** res)
// clang-format on
{
    (void) service;
    getAddrInfoCallCount++;
    lastGetAddrInfoSocktype = hints ? hints->ai_socktype : 0;
    lastGetAddrInfoFamily = hints ? hints->ai_family : 0;
    lastGetAddrInfoFlags = hints ? hints->ai_flags : 0;
    SafeString_Copy(lastGetAddrInfoHostname, sizeof(lastGetAddrInfoHostname), node ? node : "");
    if (getAddrInfoFails)
    {
        return EAI_FAIL;
    }
    /* As the real call does when it is asked for a literal and given a name. */
    if ((hints != NULL) && ((hints->ai_flags & AI_NUMERICHOST) != 0) && !IsNumericHost(node))
    {
        return EAI_NONAME;
    }
    if (answerCount > 0U)
    {
        *res = &answerInfos[0];
        return 0;
    }
    /* With no answer configured, a literal is answered as itself and a name
     * with the IPv4 default. */
    if ((node != NULL) && IsNumericHost(node))
    {
        FillAnswerFromLiteral(&literalAnswerAddr, &literalAnswerInfo, node);
        *res = &literalAnswerInfo;
        return 0;
    }
    *res = &fakeAddrInfo;
    return 0;
}

// NOLINTNEXTLINE(readability-inconsistent-declaration-parameter-name) -- POSIX API; parameter names differ from glibc internal names
void freeaddrinfo(struct addrinfo* res)
{
    (void) res;
    freeAddrInfoCallCount++;
}
