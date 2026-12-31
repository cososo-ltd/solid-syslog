#ifndef ZEPHYRSOCKETFAKE_H
#define ZEPHYRSOCKETFAKE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/net/socket.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct net_sockaddr_in;
    struct zsock_addrinfo;

    void ZephyrSocketFake_Reset(void);

    /* The descriptor zsock_socket answers with. Defaults to a valid one; a
     * negative value makes the stack refuse the socket, with errno ENFILE. */
    void ZephyrSocketFake_SetSocketResult(int result);

    unsigned ZephyrSocketFake_SocketCallCount(void);
    int ZephyrSocketFake_LastSocketFamily(void);
    int ZephyrSocketFake_LastSocketType(void);
    int ZephyrSocketFake_LastSocketProtocol(void);

    /* Makes zsock_sendto fail, returning -1 with this errno. It stays failing
     * until the next Reset. */
    void ZephyrSocketFake_SetSendToFailure(int err);

    /* zsock_sendto spy. The payload is copied, so a test reads what was sent
     * rather than the caller's buffer. */
    unsigned ZephyrSocketFake_SendToCallCount(void);
    int ZephyrSocketFake_LastSendToSocket(void);
    const void* ZephyrSocketFake_LastSendToPayload(void);
    size_t ZephyrSocketFake_LastSendToSize(void);
    int ZephyrSocketFake_LastSendToFlags(void);
    const struct net_sockaddr_in* ZephyrSocketFake_LastSendToAddress(void);
    const struct net_sockaddr_in6* ZephyrSocketFake_LastSendToIpv6Address(void);
    uint32_t ZephyrSocketFake_LastSendToAddressLength(void);

    unsigned ZephyrSocketFake_CloseCallCount(void);
    int ZephyrSocketFake_LastClosedSocket(void);

    /* The IPv4 address a successful lookup answers with, in host byte order,
     * where the test has added no answers of its own. Defaults to 0.0.0.0. */
    void ZephyrSocketFake_SetLookupResult(uint32_t address);

    /* The family stamped on that one answer, in both ai_family and the socket
     * address. Defaults to NET_AF_INET. A value that is neither IPv4 nor IPv6
     * hands back an answer in a family no adapter can use. */
    void ZephyrSocketFake_SetLookupFamily(int family);

    /* Answers a successful lookup gives in place of that one, in the order
     * added. An IPv4 address is in host byte order; an IPv6 address is its
     * sixteen bytes as they go on the wire. */
    void ZephyrSocketFake_AddLookupIpv4Answer(uint32_t address);
    void ZephyrSocketFake_AddLookupIpv6Answer(const uint8_t* address, uint8_t scope);
    /* Drops the answers added, for a test whose host answers differently the
     * next time it is looked up. */
    void ZephyrSocketFake_ForgetLookupAnswers(void);

    /* The value zsock_getaddrinfo returns. Default 0, a successful lookup; any
     * other value is returned with no answer, as Zephyr does. */
    void ZephyrSocketFake_SetLookupReturn(int value);

    /* The value a lookup asking for an address as written
     * (ZSOCK_AI_NUMERICHOST) returns. Defaults to DNS_EAI_FAIL: the host is a
     * name. */
    void ZephyrSocketFake_SetNumericHostReturn(int value);

    unsigned ZephyrSocketFake_GetAddrInfoCallCount(void);
    /* The hints of one call, counted from 0. */
    int ZephyrSocketFake_HintsFamilyOfCall(unsigned call);
    int ZephyrSocketFake_HintsFlagsOfCall(unsigned call);
    const char* ZephyrSocketFake_LastHost(void);
    const char* ZephyrSocketFake_LastService(void);
    int ZephyrSocketFake_LastHintsFamily(void);
    int ZephyrSocketFake_LastHintsSocketType(void);

    /* Zephyr takes the answer from the kernel heap, so the count is what
     * shows the adapter gave it back. */
    unsigned ZephyrSocketFake_FreeAddrInfoCallCount(void);
    const struct zsock_addrinfo* ZephyrSocketFake_LastFreed(void);

    /* What zsock_connect answers: its return value and, where that is
     * negative, the errno it leaves. Defaults to 0, connected at once. */
    void ZephyrSocketFake_SetConnectResult(int result, int err);

    unsigned ZephyrSocketFake_ConnectCallCount(void);
    int ZephyrSocketFake_LastConnectSocket(void);
    const struct net_sockaddr_in* ZephyrSocketFake_LastConnectAddress(void);
    const struct net_sockaddr_in6* ZephyrSocketFake_LastConnectIpv6Address(void);
    uint32_t ZephyrSocketFake_LastConnectAddressLength(void);

    /* What zsock_fcntl answers: its return value and, where that is negative,
     * the errno it leaves. Defaults to 0. */
    void ZephyrSocketFake_SetFcntlResult(int result, int err);

    unsigned ZephyrSocketFake_FcntlCallCount(void);
    int ZephyrSocketFake_LastFcntlSocket(void);
    int ZephyrSocketFake_LastFcntlCommand(void);
    int ZephyrSocketFake_LastFcntlFlags(void);
    /* How many of those calls came before the first zsock_connect. */
    unsigned ZephyrSocketFake_FcntlCallsBeforeConnect(void);

    /* What zsock_poll answers: its return value and, where that is negative,
     * the errno it leaves. Defaults to 1, one descriptor ready. */
    void ZephyrSocketFake_SetPollResult(int result, int err);
    /* The events zsock_poll reports for the descriptor. Defaults to
     * ZSOCK_POLLOUT, a connect that completed. */
    void ZephyrSocketFake_SetPollRevents(short revents);

    unsigned ZephyrSocketFake_PollCallCount(void);
    int ZephyrSocketFake_LastPollCount(void);
    int ZephyrSocketFake_LastPollSocket(void);
    short ZephyrSocketFake_LastPollEvents(void);
    int ZephyrSocketFake_LastPollTimeoutMs(void);

    /* The error ZSOCK_SO_ERROR holds for the socket. Defaults to 0, none. */
    void ZephyrSocketFake_SetSocketError(int err);
    /* What ZSOCK_IP_MTU answers for the socket. Defaults to 0. */
    void ZephyrSocketFake_SetIpMtu(int mtu);
    /* What ZSOCK_IPV6_MTU answers for the socket. Defaults to 0. */
    void ZephyrSocketFake_SetIpv6Mtu(int mtu);
    /* Makes zsock_getsockopt fail, returning -1 with this errno. */
    void ZephyrSocketFake_SetGetSockOptFailure(int err);

    unsigned ZephyrSocketFake_GetSockOptCallCount(void);
    int ZephyrSocketFake_LastGetSockOptSocket(void);
    int ZephyrSocketFake_LastGetSockOptLevel(void);
    int ZephyrSocketFake_LastGetSockOptName(void);

    /* The bytes the next zsock_recv hands over, up to the caller's buffer. */
    void ZephyrSocketFake_SetRecvData(const void* data, size_t size);
    /* What zsock_recv answers in place of data: 0 for a peer that has closed,
     * or -1 with this errno. Unset, it answers -1 with EAGAIN: nothing has
     * arrived, which is what an idle connection says. A read of no bytes
     * answers 0 whatever is set, as Zephyr's does. */
    void ZephyrSocketFake_SetRecvResult(ssize_t result, int err);

    unsigned ZephyrSocketFake_RecvCallCount(void);
    int ZephyrSocketFake_LastRecvSocket(void);
    size_t ZephyrSocketFake_LastRecvSize(void);
    int ZephyrSocketFake_LastRecvFlags(void);

    /* Makes zsock_setsockopt refuse one option, returning -1 with this errno.
     * Several may be set, each until the next Reset. */
    void ZephyrSocketFake_SetSetSockOptFailure(int level, int optname, int err);

    /* zsock_setsockopt spy. Each call's level, name and int value are kept. */
    unsigned ZephyrSocketFake_SetSockOptCallCount(void);
    int ZephyrSocketFake_LastSetSockOptSocket(void);
    bool ZephyrSocketFake_SetSockOptWasCalled(int level, int optname);
    /* The value the option was last set to, or -1 if it never was. */
    int ZephyrSocketFake_SetSockOptValue(int level, int optname);
    /* What the option was last set from: the caller's pointer, the size it
     * gave, and a copy of the first bytes. NULL and zero if it never was. */
    const void* ZephyrSocketFake_SetSockOptPointer(int level, int optname);
    size_t ZephyrSocketFake_SetSockOptSize(int level, int optname);
    const void* ZephyrSocketFake_SetSockOptBytes(int level, int optname);
    /* How many zsock_connect calls came before the option was last set. */
    unsigned ZephyrSocketFake_ConnectCallsBeforeSetSockOpt(int level, int optname);
    /* How many zsock_connect calls came before the first zsock_setsockopt. */
    unsigned ZephyrSocketFake_ConnectCallsBeforeFirstSetSockOpt(void);

    /* What zsock_send_all answers: 0 for all of it sent, or a negative errno.
     * Defaults to 0, and stays as set until the next Reset. */
    void ZephyrSocketFake_SetSendAllResult(int result);

    /* zsock_send_all spy. The payload is copied, so a test reads what was sent
     * rather than the caller's buffer. */
    unsigned ZephyrSocketFake_SendAllCallCount(void);
    int ZephyrSocketFake_LastSendAllSocket(void);
    const void* ZephyrSocketFake_LastSendAllPayload(void);
    size_t ZephyrSocketFake_LastSendAllSize(void);
    int ZephyrSocketFake_LastSendAllFlags(void);
    /* The stand-in kernel counts a tick as a millisecond. */
    int64_t ZephyrSocketFake_LastSendAllTimeoutMs(void);
    bool ZephyrSocketFake_LastSendAllAskedHowMuchWasSent(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRSOCKETFAKE_H */
