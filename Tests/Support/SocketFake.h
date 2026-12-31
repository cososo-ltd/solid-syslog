#ifndef SOCKETFAKE_H
#define SOCKETFAKE_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/socket.h>
#include <sys/types.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    void SocketFake_Reset(void);

    void SocketFake_SetSendtoFails(bool fails);
    void SocketFake_FailNextSendtoWithErrno(int errnoValue);

    int SocketFake_SendtoCallCount(void);
    const void* SocketFake_LastBuf(void);
    const char* SocketFake_LastBufAsString(void);
    size_t SocketFake_LastLen(void);
    int SocketFake_LastFlags(void);
    int SocketFake_LastAddrFamily(void);
    const char* SocketFake_LastAddrAsString(void);
    int SocketFake_LastPort(void);
    socklen_t SocketFake_LastAddrLen(void);
    /* The scope of the last IPv6 address sendto was given, 0 for any other. */
    unsigned int SocketFake_LastAddrScopeId(void);
    int SocketFake_LastSendtoFd(void);

    /* A failing socket answers -1 with errno ENFILE. */
    void SocketFake_SetSocketFails(bool fails);

    int SocketFake_SocketCallCount(void);
    int SocketFake_SocketFd(void);
    int SocketFake_SocketDomain(void);
    int SocketFake_SocketType(void);

    void SocketFake_SetSendFails(bool fails);
    void SocketFake_FailSendOnCall(int callNumber);
    void SocketFake_SetSendReturn(ssize_t value);
    void SocketFake_FailNextSendWithErrno(int errnoValue);

    int SocketFake_SendCallCount(void);
    const char* SocketFake_SendBufAsString(int callIndex);
    size_t SocketFake_SendLen(int callIndex);
    int SocketFake_LastSendFd(void);
    int SocketFake_SendFlags(int callIndex);

    void SocketFake_SetConnectFails(bool fails);
    /* When set, connect returns -1 with errno == errnoValue (e.g. EINPROGRESS so
       the non-blocking-connect path can be exercised). One-shot. */
    void SocketFake_SetConnectFailsWithErrno(int errnoValue);

    int SocketFake_ConnectCallCount(void);
    int SocketFake_LastConnectFd(void);
    int SocketFake_LastConnectPort(void);
    const char* SocketFake_LastConnectAddrAsString(void);
    int SocketFake_LastConnectAddrFamily(void);
    socklen_t SocketFake_LastConnectAddrLen(void);
    /* The scope of the last IPv6 address connect was given, 0 for any other. */
    unsigned int SocketFake_LastConnectScopeId(void);

    int SocketFake_SetSockOptCallCount(void);
    int SocketFake_LastSetSockOptLevel(void);
    int SocketFake_LastSetSockOptOptname(void);
    bool SocketFake_HasSetSockOpt(int level, int optname);
    /* Returns the int optval recorded for the most recent setsockopt call
       matching (level, optname). Captures only int-sized options (optlen ==
       sizeof(int)); other shapes are ignored. Returns 0 if no match. */
    int SocketFake_LastSetSockOptValue(int level, int optname);

    /* getsockopt configuration (models IPPROTO_IP / IP_MTU, IPPROTO_IPV6 /
       IPV6_MTU and SOL_SOCKET / SO_ERROR) */
    void SocketFake_SetIpMtu(int mtu);
    void SocketFake_SetIpMtuLookupFails(bool fails);
    void SocketFake_SetIpv6Mtu(int mtu);
    void SocketFake_SetIpv6MtuLookupFails(bool fails);
    /* SOL_SOCKET / SO_ERROR - read by the non-blocking-connect completion path.
       Defaults to 0 (success) until set. */
    void SocketFake_SetSoError(int err);
    /* A failing lookup answers -1 with errno ENOTSOCK. */
    void SocketFake_SetSoErrorLookupFails(bool fails);

    int SocketFake_GetSockOptCallCount(void);
    int SocketFake_LastGetSockOptLevel(void);
    int SocketFake_LastGetSockOptOptname(void);

    /* A failing fcntl, F_SETFL made to fail or F_GETFL given a negative return,
       leaves errno EINVAL. */
    void SocketFake_SetFcntlSetFlFails(bool fails);
    void SocketFake_SetFcntlGetFlReturn(int flags);

    int SocketFake_FcntlCallCount(void);
    int SocketFake_LastFcntlCmd(void);
    int SocketFake_LastFcntlSetFlags(void);
    bool SocketFake_FcntlSetFlSetNonBlocking(void);

    /* select configuration - three independent simulations:
       (1) successful non-blocking-connect completion: SetSelectWritable(true)
           plus SetSoError(0) - fd is writable, SO_ERROR is clear.
       (2) deferred connect failure (typical "connection refused" path on
           POSIX): SetSelectWritable(true) plus SetSoError(ECONNREFUSED) -
           the fd appears writable, getsockopt(SO_ERROR) reveals the error.
       (3) select() reporting fd in exceptfds: SetSelectError(true) - the
           production path additionally rejects fds in the exception set
           via FD_ISSET on errorSet, even though typical kernels surface
           connect failures via simulation (2) rather than exceptfds.
       SetSelectReturn overrides the syscall return value (1 ready, 0 timeout,
       -1 syscall failure, which leaves errno EINTR). Default: returns 1 (one
       fd ready, no error). */
    void SocketFake_SetSelectWritable(bool ready);
    void SocketFake_SetSelectError(bool hasError);
    void SocketFake_SetSelectReturn(int value);

    int SocketFake_SelectCallCount(void);
    long SocketFake_LastSelectTimeoutSec(void);
    long SocketFake_LastSelectTimeoutUsec(void);

    /* The next close answers -1 with this errno, then close succeeds again. */
    void SocketFake_FailNextCloseWithErrno(int errnoValue);
    int SocketFake_CloseCallCount(void);
    int SocketFake_LastClosedFd(void);

    /* recv answers -1 with errno EAGAIN until told otherwise - an idle
     * non-blocking socket. A negative value set here answers EAGAIN too. */
    void SocketFake_SetRecvReturn(ssize_t value);
    void SocketFake_FailNextRecvWithErrno(int errnoValue);

    int SocketFake_RecvCallCount(void);
    int SocketFake_LastRecvFd(void);
    const void* SocketFake_LastRecvBuf(void);
    size_t SocketFake_LastRecvLen(void);
    int SocketFake_LastRecvFlags(void);

    void SocketFake_SetGetAddrInfoFails(bool fails);
    /* getaddrinfo answers one IPv4 address, the node read as a literal, until
     * a test adds answers of its own. From then it answers those, in the order
     * they were added and whatever the hints ask for. An answer is a literal
     * of either family; an IPv6 one may carry a numeric scope, "fe80::1%3". */
    void SocketFake_AddGetAddrInfoAnswer(const char* literal);
    /* An answer of a family that has no literal, its address left zeroed. */
    void SocketFake_AddGetAddrInfoAnswerOfFamily(int family);
    /* Drops the answers added, for a test whose host answers differently the
     * next time it is looked up. */
    void SocketFake_ForgetGetAddrInfoAnswers(void);

    int SocketFake_GetAddrInfoCallCount(void);
    const char* SocketFake_LastGetAddrInfoHostname(void);
    int SocketFake_LastGetAddrInfoSocktype(void);
    int SocketFake_LastGetAddrInfoFamily(void);
    int SocketFake_LastGetAddrInfoFlags(void);

    int SocketFake_FreeAddrInfoCallCount(void);

    /* A Unix-domain socket's calls. bind, fchmod and chmod succeed until one
     * is told to fail. unlink removes the file for real unless told to fail,
     * so a path that is not there answers ENOENT. connect keeps the path of an
     * AF_UNIX address, and so does sendto. */
    const char* SocketFake_LastConnectPath(void);
    const char* SocketFake_LastSendtoPath(void);

    void SocketFake_FailNextBindWithErrno(int errnoValue);
    int SocketFake_BindCallCount(void);
    int SocketFake_LastBindFd(void);
    const char* SocketFake_LastBindPath(void);

    /* unlink records its call and removes nothing, unless a test that keeps
     * real files asks for the real removal. */
    void SocketFake_UnlinkRemovesFiles(void);
    void SocketFake_FailNextUnlinkWithErrno(int errnoValue);
    int SocketFake_UnlinkCallCount(void);
    const char* SocketFake_LastUnlinkPath(void);

    void SocketFake_FailNextFchmodWithErrno(int errnoValue);
    int SocketFake_FchmodCallCount(void);
    int SocketFake_LastFchmodFd(void);
    unsigned int SocketFake_LastFchmodMode(void);

    void SocketFake_FailNextChmodWithErrno(int errnoValue);
    int SocketFake_ChmodCallCount(void);
    const char* SocketFake_LastChmodPath(void);
    unsigned int SocketFake_LastChmodMode(void);

    /* What lstat finds, whatever path it is asked about: nothing until a
     * bind succeeds, a socket from then until an unlink succeeds. A test can
     * say otherwise, and can stop bind from leaving a file. The identity
     * lstat reports is the same until a test changes it. */
    enum SocketFakePathHolds
    {
        SOCKETFAKE_PATH_HOLDS_NOTHING,
        SOCKETFAKE_PATH_HOLDS_A_SOCKET,
        SOCKETFAKE_PATH_HOLDS_A_FILE
    };

    void SocketFake_SetPathHolds(enum SocketFakePathHolds holds);
    void SocketFake_FailNextLstatWithErrno(int errnoValue);
    void SocketFake_BindMakesNoFile(void);
    void SocketFake_SetFileIdentity(unsigned long device, unsigned long inode);

    /* socket, fchmod, unlink, bind, chmod and close, in the order they were
     * called, as their names with a space between. */
    const char* SocketFake_CallLog(void);

    /* The next recv copies these bytes into its buffer and answers their
     * count, as one waiting datagram would. It is given once. */
    void SocketFake_SetRecvData(const void* data, size_t length);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOCKETFAKE_H */
