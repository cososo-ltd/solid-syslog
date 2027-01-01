#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>

#include <cerrno>
#include <cstdint>
#include <cstring>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "ZephyrSocketFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogStreamCategories.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrStream.h"
#include "SolidSyslogZephyrStreamErrors.h"

// clang-format off
// 6514 rather than 514: 514 is 0x0202, so host and network order are the same
// bytes and an assertion on the port would hold whichever the adapter wrote.
static const uint16_t TEST_PORT       = 6514U;
static const uint32_t TEST_IPV4       = 0xC000020AU;
static const uint8_t  TEST_IPV6[16]   = {0x20, 0x01, 0x0D, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x0A};
static const int      TEST_DESCRIPTOR = 7;
static const uint32_t TEST_CONNECT_TIMEOUT_MS = 20U;
static const char     TEST_PAYLOAD[]  = "<14>1 message";
static const size_t   TEST_PAYLOAD_SIZE = sizeof(TEST_PAYLOAD) - 1U;
static void* const    TEST_CONTEXT    = reinterpret_cast<void*>(0xABCDU);
// clang-format on

// clang-format off
#define CHECK_SOCKET_CLOSED_ONCE(descriptor)                            \
    {                                                                   \
        LONGS_EQUAL(1U, ZephyrSocketFake_CloseCallCount());             \
        LONGS_EQUAL((descriptor), ZephyrSocketFake_LastClosedSocket()); \
    }
// clang-format on

namespace
{
unsigned FakeGetConnectTimeoutMs_CallCount = 0U;
void* FakeGetConnectTimeoutMs_LastContext = nullptr;
uint32_t FakeGetConnectTimeoutMs_ReturnValue = TEST_CONNECT_TIMEOUT_MS;

extern "C" uint32_t FakeGetConnectTimeoutMs(void* context)
{
    FakeGetConnectTimeoutMs_CallCount++;
    FakeGetConnectTimeoutMs_LastContext = context;
    return FakeGetConnectTimeoutMs_ReturnValue;
}
} // namespace

// clang-format off
TEST_GROUP(SolidSyslogZephyrStream)
{
    struct SolidSyslogStream*  stream  = nullptr;
    struct SolidSyslogAddress* address = nullptr;

    void setup() override
    {
        ZephyrSocketFake_Reset();
        FakeGetConnectTimeoutMs_CallCount = 0U;
        FakeGetConnectTimeoutMs_LastContext = nullptr;
        FakeGetConnectTimeoutMs_ReturnValue = TEST_CONNECT_TIMEOUT_MS;
        stream  = SolidSyslogZephyrStream_Create(nullptr);
        address = SolidSyslogZephyrAddress_Create();
        struct net_sockaddr_in sin = {};
        sin.sin_family             = NET_AF_INET;
        sin.sin_port               = net_htons(TEST_PORT);
        sin.sin_addr.s_addr        = net_htonl(TEST_IPV4);
        SolidSyslogZephyrAddress_SetSockaddrIn(address, &sin);
        // Installed after the pool draws above, so an event count starts clean.
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogZephyrAddress_Destroy(address);
        SolidSyslogZephyrStream_Destroy(stream);
    }

    [[nodiscard]] bool Open() const
    {
        return SolidSyslogStream_Open(stream, address);
    }

    /* Point the fixture's address at an IPv6 destination. */
    void useAnIpv6Destination() const
    {
        struct net_sockaddr_in6 sin6 = {};
        sin6.sin6_family             = NET_AF_INET6;
        sin6.sin6_port               = net_htons(TEST_PORT);
        (void) memcpy(sin6.sin6_addr.s6_addr, TEST_IPV6, sizeof(TEST_IPV6));
        *SolidSyslogZephyrAddress_AsSockaddrIn6(address) = sin6;
    }
};

// clang-format on

TEST(SolidSyslogZephyrStream, OpenTakesAnIpv4TcpSocket)
{
    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, ZephyrSocketFake_SocketCallCount());
    LONGS_EQUAL(NET_AF_INET, ZephyrSocketFake_LastSocketFamily());
    LONGS_EQUAL(NET_SOCK_STREAM, ZephyrSocketFake_LastSocketType());
    LONGS_EQUAL(NET_IPPROTO_TCP, ZephyrSocketFake_LastSocketProtocol());
}

TEST(SolidSyslogZephyrStream, OpenToAnIpv6DestinationTakesAnIpv6TcpSocket)
{
    useAnIpv6Destination();

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, ZephyrSocketFake_SocketCallCount());
    LONGS_EQUAL(NET_AF_INET6, ZephyrSocketFake_LastSocketFamily());
    LONGS_EQUAL(NET_SOCK_STREAM, ZephyrSocketFake_LastSocketType());
    LONGS_EQUAL(NET_IPPROTO_TCP, ZephyrSocketFake_LastSocketProtocol());
}

TEST(SolidSyslogZephyrStream, OpenToAnIpv6DestinationConnectsToTheWholeIpv6Address)
{
    useAnIpv6Destination();

    CHECK_TRUE(Open());

    LONGS_EQUAL(NET_AF_INET6, ZephyrSocketFake_LastConnectIpv6Address()->sin6_family);
    LONGS_EQUAL(net_htons(TEST_PORT), ZephyrSocketFake_LastConnectIpv6Address()->sin6_port);
    MEMCMP_EQUAL(TEST_IPV6, ZephyrSocketFake_LastConnectIpv6Address()->sin6_addr.s6_addr, sizeof(TEST_IPV6));
    LONGS_EQUAL(sizeof(struct net_sockaddr_in6), ZephyrSocketFake_LastConnectAddressLength());
}

TEST(SolidSyslogZephyrStream, OpenConnectsToTheAddressOnThatSocket)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, ZephyrSocketFake_ConnectCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastConnectSocket());
    LONGS_EQUAL(net_htons(TEST_PORT), ZephyrSocketFake_LastConnectAddress()->sin_port);
    LONGS_EQUAL(net_htonl(TEST_IPV4), ZephyrSocketFake_LastConnectAddress()->sin_addr.s_addr);
    LONGS_EQUAL(sizeof(struct net_sockaddr_in), ZephyrSocketFake_LastConnectAddressLength());
}

TEST(SolidSyslogZephyrStream, OpenMakesTheSocketNonBlockingBeforeItConnects)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, ZephyrSocketFake_FcntlCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastFcntlSocket());
    LONGS_EQUAL(ZVFS_F_SETFL, ZephyrSocketFake_LastFcntlCommand());
    LONGS_EQUAL(ZVFS_O_NONBLOCK, ZephyrSocketFake_LastFcntlFlags());
    LONGS_EQUAL(1U, ZephyrSocketFake_FcntlCallsBeforeConnect());
}

TEST(SolidSyslogZephyrStream, AConnectStillInProgressWaitsForTheSocketToBecomeWritable)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, ZephyrSocketFake_PollCallCount());
    LONGS_EQUAL(1, ZephyrSocketFake_LastPollCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastPollSocket());
    LONGS_EQUAL(ZSOCK_POLLOUT, ZephyrSocketFake_LastPollEvents());
}

TEST(SolidSyslogZephyrStream, AConnectThatCompletesAtOnceDoesNotWait)
{
    CHECK_TRUE(Open());

    LONGS_EQUAL(0U, ZephyrSocketFake_PollCallCount());
}

TEST(SolidSyslogZephyrStream, TheWaitIsBoundedByTheTunableWhenTheIntegratorInstallsNoGetter)
{
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS, ZephyrSocketFake_LastPollTimeoutMs());
}

TEST(SolidSyslogZephyrStream, TheWaitIsBoundedByTheInstalledGetterReadOnEveryAttempt)
{
    SolidSyslogZephyrStream_Destroy(stream);
    const struct SolidSyslogZephyrStreamConfig tuned = {FakeGetConnectTimeoutMs, TEST_CONTEXT, nullptr};
    stream = SolidSyslogZephyrStream_Create(&tuned);
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());
    SolidSyslogStream_Close(stream);
    CHECK_TRUE(Open());

    LONGS_EQUAL(TEST_CONNECT_TIMEOUT_MS, ZephyrSocketFake_LastPollTimeoutMs());
    LONGS_EQUAL(2U, FakeGetConnectTimeoutMs_CallCount);
    POINTERS_EQUAL(TEST_CONTEXT, FakeGetConnectTimeoutMs_LastContext);
}

TEST(SolidSyslogZephyrStream, AConfigThatInstallsNoGetterStillBoundsTheWaitByTheTunable)
{
    SolidSyslogZephyrStream_Destroy(stream);
    const struct SolidSyslogZephyrStreamConfig untuned = {nullptr, nullptr, nullptr};
    stream = SolidSyslogZephyrStream_Create(&untuned);
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS, ZephyrSocketFake_LastPollTimeoutMs());
}

TEST(SolidSyslogZephyrStream, ADeadlineLongerThanTheMaximumIsBoundedToIt)
{
    SolidSyslogZephyrStream_Destroy(stream);
    const struct SolidSyslogZephyrStreamConfig tuned = {FakeGetConnectTimeoutMs, TEST_CONTEXT, nullptr};
    stream = SolidSyslogZephyrStream_Create(&tuned);
    FakeGetConnectTimeoutMs_ReturnValue = UINT32_MAX;
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS_MAX, ZephyrSocketFake_LastPollTimeoutMs());
}

TEST(SolidSyslogZephyrStream, AWritableSocketIsConfirmedByReadingTheDeferredError)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, ZephyrSocketFake_GetSockOptCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastGetSockOptSocket());
    LONGS_EQUAL(ZSOCK_SOL_SOCKET, ZephyrSocketFake_LastGetSockOptLevel());
    LONGS_EQUAL(ZSOCK_SO_ERROR, ZephyrSocketFake_LastGetSockOptName());
}

TEST(SolidSyslogZephyrStream, AConnectThatFailedAfterTheSynIsRefusedAndReported)
{
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);
    ZephyrSocketFake_SetSocketError(ECONNREFUSED);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ECONNREFUSED
    );
}

TEST(SolidSyslogZephyrStream, AConnectBudgetThatExpiresIsReportedAsATimeout)
{
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);
    ZephyrSocketFake_SetPollResult(0, 0);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_TIMED_OUT
    );
}

TEST(SolidSyslogZephyrStream, AWaitTheStackCannotKeepIsRefusedWithTheStacksErrno)
{
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);
    ZephyrSocketFake_SetPollResult(-1, ENOMEM);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ENOMEM
    );
}

TEST(SolidSyslogZephyrStream, AWaitThatEndsWithTheSocketNotWritableIsRefusedNotTimedOut)
{
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);
    ZephyrSocketFake_SetPollRevents(ZSOCK_POLLHUP);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED
    );
}

TEST(SolidSyslogZephyrStream, AWaitThatEndsInErrorCarriesThePendingSocketError)
{
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);
    ZephyrSocketFake_SetPollRevents(ZSOCK_POLLERR);
    ZephyrSocketFake_SetSocketError(ECONNRESET);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ECONNRESET
    );
}

TEST(SolidSyslogZephyrStream, AWritableSocketWhoseDeferredErrorCannotBeReadIsRefusedWithTheLookupsErrno)
{
    ZephyrSocketFake_SetConnectResult(-1, EINPROGRESS);
    ZephyrSocketFake_SetGetSockOptFailure(EBADF);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        EBADF
    );
}

TEST(SolidSyslogZephyrStream, ADestinationThatRefusesImmediatelyIsReportedAsRefused)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    LONGS_EQUAL(0U, ZephyrSocketFake_PollCallCount());
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ECONNREFUSED
    );
}

TEST(SolidSyslogZephyrStream, AStackThatWillNotStartTheAttemptIsALocalFailure)
{
    ZephyrSocketFake_SetConnectResult(-1, ENOBUFS);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_NOT_STARTED,
        ENOBUFS
    );
}

TEST(SolidSyslogZephyrStream, ADestinationTheStackGaveUpOnIsReportedAsRefused)
{
    ZephyrSocketFake_SetConnectResult(-1, ETIMEDOUT);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ETIMEDOUT
    );
}

TEST(SolidSyslogZephyrStream, AStackWithNoSocketToGiveIsReportedAndNothingIsAttempted)
{
    ZephyrSocketFake_SetSocketResult(-1);

    CHECK_FALSE(Open());

    LONGS_EQUAL(0U, ZephyrSocketFake_FcntlCallCount());
    LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallCount());
    LONGS_EQUAL(0U, ZephyrSocketFake_CloseCallCount());
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_ENDPOINT_UNAVAILABLE,
        ENFILE
    );
}

TEST(SolidSyslogZephyrStream, AStackThatWillNotMakeTheSocketNonBlockingIsReportedAndNothingIsAttempted)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    ZephyrSocketFake_SetFcntlResult(-1, EBADF);

    CHECK_FALSE(Open());

    LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallCount());
    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_ENDPOINT_UNAVAILABLE,
        EBADF
    );
}

TEST(SolidSyslogZephyrStream, AConnectThatFailsLeavesNoSocketOpen)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrStream, CloseReleasesTheSocket)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    (void) Open();

    SolidSyslogStream_Close(stream);

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrStream, OpeningAStreamThatIsAlreadyOpenIsRefusedAndReported)
{
    (void) Open();
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_TCP_STREAM_ERROR_ALREADY_OPEN
    );
}

TEST(SolidSyslogZephyrStream, TheSameRefusalIsReportedAgainAfterAConnectionInBetween)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);
    CHECK_FALSE(Open());
    ZephyrSocketFake_SetConnectResult(0, 0);
    CHECK_TRUE(Open());
    SolidSyslogStream_Close(stream);
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrStream, TheSameRefusalIsNotReportedAgainAfterAConnectionAbandonedAbove)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);
    CHECK_FALSE(Open());
    ZephyrSocketFake_SetConnectResult(0, 0);
    CHECK_TRUE(Open());
    SolidSyslogStream_OpenAbandoned(stream);
    SolidSyslogStream_Close(stream);
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrStream, CloseWithNothingOpenClosesNoDescriptor)
{
    SolidSyslogStream_Close(stream);

    LONGS_EQUAL(0U, ZephyrSocketFake_CloseCallCount());
}

TEST(SolidSyslogZephyrStream, ASecondCloseDoesNotCloseTheDescriptorAgain)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    (void) Open();
    SolidSyslogStream_Close(stream);

    SolidSyslogStream_Close(stream);

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrStream, OpeningAStreamThatIsAlreadyOpenLeavesTheSocketItHoldsUntouched)
{
    (void) Open();

    (void) Open();

    CALLED_FAKE(ZephyrSocketFake_Socket, ONCE);
    CALLED_FAKE(ZephyrSocketFake_Close, NEVER);
}

TEST(SolidSyslogZephyrStream, ARepeatedRefusalIsReportedOnce)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());
    CHECK_FALSE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrStream, ADifferentFailureInTheSameRunIsReported)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);
    CHECK_FALSE(Open());
    ZephyrSocketFake_SetConnectResult(-1, ENOBUFS);

    CHECK_FALSE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_NOT_STARTED, ErrorHandlerFake_LastDetail());
}

TEST(SolidSyslogZephyrStream, ReadAnswersTheBytesThePeerSent)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    (void) Open();
    ZephyrSocketFake_SetRecvData(TEST_PAYLOAD, TEST_PAYLOAD_SIZE);
    char received[sizeof(TEST_PAYLOAD)] = {};

    LONGS_EQUAL(TEST_PAYLOAD_SIZE, SolidSyslogStream_Read(stream, received, sizeof(received)));

    MEMCMP_EQUAL(TEST_PAYLOAD, received, TEST_PAYLOAD_SIZE);
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastRecvSocket());
    LONGS_EQUAL(sizeof(received), ZephyrSocketFake_LastRecvSize());
    LONGS_EQUAL(0, ZephyrSocketFake_LastRecvFlags());
}

TEST(SolidSyslogZephyrStream, ReadAnswersZeroWhenThereIsNothingToReadAndKeepsTheConnection)
{
    (void) Open();
    char received[sizeof(TEST_PAYLOAD)] = {};

    LONGS_EQUAL(0, SolidSyslogStream_Read(stream, received, sizeof(received)));

    LONGS_EQUAL(0U, ZephyrSocketFake_CloseCallCount());
}

TEST(SolidSyslogZephyrStream, ReadTearsTheConnectionDownWhenThePeerClosedIt)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    (void) Open();
    ZephyrSocketFake_SetRecvResult(0, 0);
    char received[sizeof(TEST_PAYLOAD)] = {};

    CHECK_TRUE(SolidSyslogStream_Read(stream, received, sizeof(received)) < 0);

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrStream, ReadTearsTheConnectionDownWhenTheStackReportsAFault)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    (void) Open();
    ZephyrSocketFake_SetRecvResult(-1, ECONNRESET);
    char received[sizeof(TEST_PAYLOAD)] = {};

    CHECK_TRUE(SolidSyslogStream_Read(stream, received, sizeof(received)) < 0);

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrStream, OpenTurnsOffCoalescingOnTheConnectedSocket)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);

    CHECK_TRUE(Open());

    CHECK_TRUE(ZephyrSocketFake_SetSockOptWasCalled(NET_IPPROTO_TCP, ZSOCK_TCP_NODELAY));
    LONGS_EQUAL(1, ZephyrSocketFake_SetSockOptValue(NET_IPPROTO_TCP, ZSOCK_TCP_NODELAY));
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastSetSockOptSocket());
    LONGS_EQUAL(1U, ZephyrSocketFake_ConnectCallsBeforeFirstSetSockOpt());
}

TEST(SolidSyslogZephyrStream, OpenTurnsOnKeepaliveWithTheLibrarysTimings)
{
    CHECK_TRUE(Open());

    LONGS_EQUAL(1, ZephyrSocketFake_SetSockOptValue(ZSOCK_SOL_SOCKET, ZSOCK_SO_KEEPALIVE));
    LONGS_EQUAL(
        SOLIDSYSLOG_TCP_KEEPALIVE_IDLE_SECONDS,
        ZephyrSocketFake_SetSockOptValue(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPIDLE)
    );
    LONGS_EQUAL(
        SOLIDSYSLOG_TCP_KEEPALIVE_INTERVAL_SECONDS,
        ZephyrSocketFake_SetSockOptValue(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPINTVL)
    );
    LONGS_EQUAL(
        SOLIDSYSLOG_TCP_KEEPALIVE_PROBE_COUNT,
        ZephyrSocketFake_SetSockOptValue(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPCNT)
    );
}

TEST(SolidSyslogZephyrStream, ARefusedSocketOptionIsReportedAndTheConnectionStillOpens)
{
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_NODELAY, EINVAL);

    CHECK_TRUE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_OPTION_REFUSED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_SOCKET_OPTION_REFUSED
    );
}

TEST(SolidSyslogZephyrStream, AKeepaliveSwitchTheStackRefusesIsReported)
{
    ZephyrSocketFake_SetSetSockOptFailure(ZSOCK_SOL_SOCKET, ZSOCK_SO_KEEPALIVE, EINVAL);

    CHECK_TRUE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_OPTION_REFUSED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_SOCKET_OPTION_REFUSED
    );
}

// A build without CONFIG_NET_TCP_KEEPALIVE answers ENOPROTOOPT for the option.
TEST(SolidSyslogZephyrStream, ABuildWithoutKeepaliveIsNotReportedAndIsAskedForNothingMore)
{
    ZephyrSocketFake_SetSetSockOptFailure(ZSOCK_SOL_SOCKET, ZSOCK_SO_KEEPALIVE, ENOPROTOOPT);

    CHECK_TRUE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
    CHECK_FALSE(ZephyrSocketFake_SetSockOptWasCalled(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPIDLE));
    CHECK_FALSE(ZephyrSocketFake_SetSockOptWasCalled(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPINTVL));
    CHECK_FALSE(ZephyrSocketFake_SetSockOptWasCalled(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPCNT));
}

TEST(SolidSyslogZephyrStream, AKeepaliveTimingTheStackRefusesIsReported)
{
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPCNT, EINVAL);

    CHECK_TRUE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_OPTION_REFUSED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_SOCKET_OPTION_REFUSED
    );
}

TEST(SolidSyslogZephyrStream, AKeepaliveIdlePeriodTheStackRefusesIsReported)
{
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPIDLE, EINVAL);

    CHECK_TRUE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrStream, AKeepaliveProbeIntervalTheStackRefusesIsReported)
{
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPINTVL, EINVAL);

    CHECK_TRUE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrStream, AStackThatRefusesEveryOptionStillReportsOnlyOnce)
{
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_NODELAY, EINVAL);
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPIDLE, EINVAL);
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPINTVL, EINVAL);
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_KEEPCNT, EINVAL);

    CHECK_TRUE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrStream, AConnectThatFailsSetsNoOptionAndReportsOnlyTheConnectFailure)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);
    ZephyrSocketFake_SetSetSockOptFailure(NET_IPPROTO_TCP, ZSOCK_TCP_NODELAY, EINVAL);

    CHECK_FALSE(Open());

    LONGS_EQUAL(0U, ZephyrSocketFake_SetSockOptCallCount());
    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED, ErrorHandlerFake_LastDetail());
}

TEST(SolidSyslogZephyrStream, VersionIsZeroBecauseAPlainSocketHasNothingThatMoves)
{
    LONGS_EQUAL(0U, SolidSyslogStream_Version(stream));
}

TEST(SolidSyslogZephyrStream, TheErrorSourceNamesItsDetailsThroughTcpStreamErrors)
{
    CHECK(SolidSyslogTcpStreamErrors_Name == SolidSyslogZephyrStreamErrorSource.DetailName);
}

TEST(SolidSyslogZephyrStream, SendHandsTheWholePayloadToZephyrToSendAllOfIt)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    (void) Open();

    CHECK_TRUE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(1U, ZephyrSocketFake_SendAllCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastSendAllSocket());
    LONGS_EQUAL(TEST_PAYLOAD_SIZE, ZephyrSocketFake_LastSendAllSize());
    MEMCMP_EQUAL(TEST_PAYLOAD, ZephyrSocketFake_LastSendAllPayload(), TEST_PAYLOAD_SIZE);
    LONGS_EQUAL(0, ZephyrSocketFake_LastSendAllFlags());
    CHECK_FALSE(ZephyrSocketFake_LastSendAllAskedHowMuchWasSent());
}

// Zephyr's TCP does not half-close: once the peer has closed its end the stack
// refuses a send with ENOTCONN, so the record is never taken and lost.
TEST(SolidSyslogZephyrStream, ASendZephyrRefusesAfterThePeerClosedIsRefusedAndClosesTheStream)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    (void) Open();
    ZephyrSocketFake_SetSendAllResult(-ENOTCONN);

    CHECK_FALSE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrStream, ASendWaitsForRoomNoLongerThanTheTunableWhenNoGetterIsInstalled)
{
    (void) Open();

    CHECK_TRUE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS, ZephyrSocketFake_LastSendAllTimeoutMs());
}

TEST(SolidSyslogZephyrStream, ASendTheWindowHasNoRoomForInTimeIsTakenAsADeadConnectionAndClosesIt)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    (void) Open();
    ZephyrSocketFake_SetSendAllResult(-ETIMEDOUT);

    CHECK_FALSE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrStream, ASendWaitsForRoomNoLongerThanTheDeadlineTheGetterGives)
{
    SolidSyslogZephyrStream_Destroy(stream);
    const struct SolidSyslogZephyrStreamConfig tuned = {FakeGetConnectTimeoutMs, TEST_CONTEXT, nullptr};
    stream = SolidSyslogZephyrStream_Create(&tuned);
    (void) Open();
    FakeGetConnectTimeoutMs_CallCount = 0U;
    FakeGetConnectTimeoutMs_LastContext = nullptr;

    CHECK_TRUE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(TEST_CONNECT_TIMEOUT_MS, ZephyrSocketFake_LastSendAllTimeoutMs());
    LONGS_EQUAL(1U, FakeGetConnectTimeoutMs_CallCount);
    POINTERS_EQUAL(TEST_CONTEXT, FakeGetConnectTimeoutMs_LastContext);
}

// Zephyr answers a zero-length read with 0 and reads nothing, which is not a
// peer that has closed.
TEST(SolidSyslogZephyrStream, AReadOfNothingAnswersZeroAndKeepsTheConnection)
{
    (void) Open();
    char received[1] = {};

    LONGS_EQUAL(0, SolidSyslogStream_Read(stream, received, 0U));

    LONGS_EQUAL(0U, ZephyrSocketFake_CloseCallCount());
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrStreamPool)
{
    struct SolidSyslogStream*  pooled[SOLIDSYSLOG_TCP_STREAM_POOL_SIZE] = {};
    struct SolidSyslogStream*  overflow                               = nullptr;
    struct SolidSyslogAddress* address                                = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrStream_Destroy(handle);
            }
        }
        if (address != nullptr)
        {
            SolidSyslogZephyrAddress_Destroy(address);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogZephyrStream_Create(nullptr);
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrStreamPool, FillingPoolThenOverflowReturnsTheNullStream)
{
    FillPool();

    overflow = SolidSyslogZephyrStream_Create(nullptr);

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), overflow);
}

TEST(SolidSyslogZephyrStreamPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrStream_Create(nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrStreamPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrStream_Create(nullptr);

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrStreamPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogZephyrStream_Create(nullptr);

    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogZephyrStreamPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogZephyrStream_Create(nullptr);
    ConfigLockFake_Install();

    SolidSyslogZephyrStream_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrStreamPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogZephyrStream_Destroy(reinterpret_cast<struct SolidSyslogStream*>(&stranger));

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrStreamPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogZephyrStream_Destroy(reinterpret_cast<struct SolidSyslogStream*>(&stranger));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_TCP_STREAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrStreamPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogZephyrStream_Create(nullptr);
    SolidSyslogZephyrStream_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrStream_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_TCP_STREAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrStreamPool, DestroyClosesASocketTheStreamStillHoldsOpen)
{
    pooled[0] = SolidSyslogZephyrStream_Create(nullptr);
    address = SolidSyslogZephyrAddress_Create();
    ZephyrSocketFake_Reset();
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(SolidSyslogStream_Open(pooled[0], address));

    SolidSyslogZephyrStream_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrStreamPool, SendingAfterDestroyIsASafeNoOp)
{
    struct SolidSyslogStream* stale = SolidSyslogZephyrStream_Create(nullptr);
    SolidSyslogZephyrStream_Destroy(stale);
    ZephyrSocketFake_Reset();

    CHECK_TRUE(SolidSyslogStream_Send(stale, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(0U, ZephyrSocketFake_SendAllCallCount());
}
