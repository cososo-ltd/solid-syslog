#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "lwip/sockets.h"

#include <cerrno>
#include <cstdint>
#include <cstring>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "LwipSocketsFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipSocketAddress.h"
#include "SolidSyslogLwipSocketAddressPrivate.h"
#include "SolidSyslogLwipSocketTcpStream.h"
#include "SolidSyslogLwipSocketTcpStreamErrors.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogStreamCategories.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogError.h"

static const struct SolidSyslogLwipSocketTcpStreamConfig config = {nullptr, nullptr};

// clang-format off
// 6514 rather than 514: 514 is 0x0202, so host and network order are the same
// bytes and an assertion on the port would hold whichever the adapter wrote.
static const uint16_t TEST_PORT       = 6514U;
static const uint32_t TEST_IPV4       = 0xC000020AU;
// 2001:db8::1, in the documentation prefix.
static const uint8_t  TEST_IPV6_BYTES[16] = {0x20U, 0x01U, 0x0DU, 0xB8U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0x01U};
static const uint32_t TEST_IPV6_SCOPE = 3U;
static const int      TEST_DESCRIPTOR = 7;
static const uint32_t TEST_CONNECT_TIMEOUT_MS = 20U;
static const uint32_t TEST_CONNECT_TIMEOUT_MS_MAX = 300000U;
static const char     TEST_PAYLOAD[]  = "<14>1 message";
static const size_t   TEST_PAYLOAD_SIZE = sizeof(TEST_PAYLOAD) - 1U;
static void* const    TEST_CONTEXT    = reinterpret_cast<void*>(0xABCDU);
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
#define CHECK_SOCKET_CLOSED_ONCE(descriptor)                           \
    {                                                                  \
        LONGS_EQUAL(1U, LwipSocketsFake_CloseCallCount());             \
        LONGS_EQUAL((descriptor), LwipSocketsFake_LastClosedSocket()); \
    }
// clang-format on

// clang-format off
TEST_GROUP(SolidSyslogLwipSocketTcpStream)
{
    struct SolidSyslogStream*  stream  = nullptr;
    struct SolidSyslogAddress* address = nullptr;

    void setup() override
    {
        LwipSocketsFake_Reset();
        FakeGetConnectTimeoutMs_CallCount = 0U;
        FakeGetConnectTimeoutMs_LastContext = nullptr;
        FakeGetConnectTimeoutMs_ReturnValue = TEST_CONNECT_TIMEOUT_MS;
        stream  = SolidSyslogLwipSocketTcpStream_Create(&config);
        address = SolidSyslogLwipSocketAddress_Create();
        struct sockaddr_in sin = {};
        sin.sin_family         = AF_INET;
        sin.sin_addr.s_addr    = lwip_htonl(TEST_IPV4);
        SolidSyslogLwipSocketAddress_SetIpv4(address, &sin, TEST_PORT);
        // Installed after the pool draws above, so an event count starts clean.
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogLwipSocketAddress_Destroy(address);
        SolidSyslogLwipSocketTcpStream_Destroy(stream);
    }

    [[nodiscard]] bool Open() const
    {
        return SolidSyslogStream_Open(stream, address);
    }

    /* Replaces the IPv4 destination setup() wrote with an IPv6 one. */
    void UseAnIpv6Destination() const
    {
        struct sockaddr_in6 sin6 = {};
        sin6.sin6_family         = AF_INET6;
        sin6.sin6_scope_id       = TEST_IPV6_SCOPE;
        memcpy(&sin6.sin6_addr, TEST_IPV6_BYTES, sizeof(TEST_IPV6_BYTES));
        SolidSyslogLwipSocketAddress_SetIpv6(address, &sin6, TEST_PORT);
    }
};

// clang-format on

TEST(SolidSyslogLwipSocketTcpStream, OpenTakesAnIpv4TcpSocket)
{
    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, LwipSocketsFake_SocketCallCount());
    LONGS_EQUAL(AF_INET, LwipSocketsFake_LastSocketDomain());
    LONGS_EQUAL(SOCK_STREAM, LwipSocketsFake_LastSocketType());
    LONGS_EQUAL(0, LwipSocketsFake_LastSocketProtocol());
}

TEST(SolidSyslogLwipSocketTcpStream, OpenToAnIpv6DestinationTakesAnIpv6Socket)
{
    UseAnIpv6Destination();

    CHECK_TRUE(Open());

    LONGS_EQUAL(AF_INET6, LwipSocketsFake_LastSocketDomain());
}

TEST(SolidSyslogLwipSocketTcpStream, OpenToAnIpv6DestinationConnectsWithTheLengthOfSockaddrIn6)
{
    UseAnIpv6Destination();

    CHECK_TRUE(Open());

    LONGS_EQUAL(sizeof(struct sockaddr_in6), LwipSocketsFake_LastConnectAddressLength());
}

TEST(SolidSyslogLwipSocketTcpStream, OpenToAnIpv6DestinationConnectsToThatAddress)
{
    UseAnIpv6Destination();

    CHECK_TRUE(Open());

    LONGS_EQUAL(AF_INET6, LwipSocketsFake_LastConnectAddress6()->sin6_family);
    MEMCMP_EQUAL(TEST_IPV6_BYTES, &LwipSocketsFake_LastConnectAddress6()->sin6_addr, sizeof(TEST_IPV6_BYTES));
}

TEST(SolidSyslogLwipSocketTcpStream, OpenToAnIpv6DestinationConnectsToItsPort)
{
    UseAnIpv6Destination();

    CHECK_TRUE(Open());

    LONGS_EQUAL(lwip_htons(TEST_PORT), LwipSocketsFake_LastConnectAddress6()->sin6_port);
}

TEST(SolidSyslogLwipSocketTcpStream, OpenToAnIpv6DestinationKeepsItsScope)
{
    UseAnIpv6Destination();

    CHECK_TRUE(Open());

    LONGS_EQUAL(TEST_IPV6_SCOPE, LwipSocketsFake_LastConnectAddress6()->sin6_scope_id);
}

TEST(SolidSyslogLwipSocketTcpStream, AStackThatWillNotMakeTheSocketNonBlockingIsReportedAndNothingIsAttempted)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    LwipSocketsFake_SetFcntlResult(-1);

    CHECK_FALSE(Open());

    LONGS_EQUAL(0U, LwipSocketsFake_ConnectCallCount());
    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_ENDPOINT_UNAVAILABLE,
        EINVAL
    );
}

TEST(SolidSyslogLwipSocketTcpStream, OpenConnectsToTheAddressOnThatSocket)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, LwipSocketsFake_ConnectCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, LwipSocketsFake_LastConnectSocket());
    LONGS_EQUAL(lwip_htons(TEST_PORT), LwipSocketsFake_LastConnectAddress()->sin_port);
    LONGS_EQUAL(lwip_htonl(TEST_IPV4), LwipSocketsFake_LastConnectAddress()->sin_addr.s_addr);
    LONGS_EQUAL(sizeof(struct sockaddr_in), LwipSocketsFake_LastConnectAddressLength());
}

TEST(SolidSyslogLwipSocketTcpStream, OpenMakesTheSocketNonBlockingBeforeItConnects)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, LwipSocketsFake_FcntlCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, LwipSocketsFake_LastFcntlSocket());
    LONGS_EQUAL(F_SETFL, LwipSocketsFake_LastFcntlCommand());
    LONGS_EQUAL(O_NONBLOCK, LwipSocketsFake_LastFcntlValue());
    LONGS_EQUAL(1U, LwipSocketsFake_FcntlCallsBeforeConnect());
}

TEST(SolidSyslogLwipSocketTcpStream, AConnectStillInProgressWaitsForTheSocketToBecomeWritable)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, LwipSocketsFake_SelectCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR + 1, LwipSocketsFake_LastSelectMaxFdPlusOne());
    LONGS_EQUAL(TEST_DESCRIPTOR, LwipSocketsFake_LastSelectWriteDescriptor());
    LONGS_EQUAL(TEST_DESCRIPTOR, LwipSocketsFake_LastSelectExceptionDescriptor());
}

TEST(SolidSyslogLwipSocketTcpStream, TheWaitIsBoundedByTheTunableWhenTheIntegratorInstallsNoGetter)
{
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS, LwipSocketsFake_LastSelectTimeoutMs());
}

TEST(SolidSyslogLwipSocketTcpStream, AStreamCreatedWithNoConfigAtAllStillConnects)
{
    SolidSyslogLwipSocketTcpStream_Destroy(stream);
    stream = SolidSyslogLwipSocketTcpStream_Create(nullptr);
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS, LwipSocketsFake_LastSelectTimeoutMs());
}

TEST(SolidSyslogLwipSocketTcpStream, ADeadlineTooLargeForTheConversionIsBoundedRatherThanOverflowed)
{
    SolidSyslogLwipSocketTcpStream_Destroy(stream);
    const struct SolidSyslogLwipSocketTcpStreamConfig tuned = {FakeGetConnectTimeoutMs, TEST_CONTEXT};
    stream = SolidSyslogLwipSocketTcpStream_Create(&tuned);
    FakeGetConnectTimeoutMs_ReturnValue = UINT32_MAX;
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(TEST_CONNECT_TIMEOUT_MS_MAX, LwipSocketsFake_LastSelectTimeoutMs());
}

TEST(SolidSyslogLwipSocketTcpStream, TheWaitIsBoundedByTheInstalledGetterReadOnEveryAttempt)
{
    SolidSyslogLwipSocketTcpStream_Destroy(stream);
    const struct SolidSyslogLwipSocketTcpStreamConfig tuned = {FakeGetConnectTimeoutMs, TEST_CONTEXT};
    stream = SolidSyslogLwipSocketTcpStream_Create(&tuned);
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());
    SolidSyslogStream_Close(stream);
    CHECK_TRUE(Open());

    LONGS_EQUAL(TEST_CONNECT_TIMEOUT_MS, LwipSocketsFake_LastSelectTimeoutMs());
    LONGS_EQUAL(2U, FakeGetConnectTimeoutMs_CallCount);
    POINTERS_EQUAL(TEST_CONTEXT, FakeGetConnectTimeoutMs_LastContext);
}

TEST(SolidSyslogLwipSocketTcpStream, AWritableSocketIsConfirmedByReadingTheDeferredError)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);

    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, LwipSocketsFake_GetSockOptCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, LwipSocketsFake_LastGetSockOptSocket());
    LONGS_EQUAL(SOL_SOCKET, LwipSocketsFake_LastGetSockOptLevel());
    LONGS_EQUAL(SO_ERROR, LwipSocketsFake_LastGetSockOptName());
}

TEST(SolidSyslogLwipSocketTcpStream, AConnectThatFailedAfterTheSynIsRefusedAndReported)
{
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetSocketError(ECONNREFUSED);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ECONNREFUSED
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AWaitTheStackCannotKeepIsRefusedWithTheStacksErrno)
{
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetSelectResult(-1);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        EINTR
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AConnectBudgetThatExpiresIsReportedAsATimeout)
{
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetSelectResult(0);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_TIMED_OUT
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AWaitTheStackEndsInTheExceptionSetIsRefusedNotTimedOut)
{
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetSelectSignalsException();

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AWaitTheStackEndsWritableAndInTheExceptionSetIsRefused)
{
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetSelectSignalsWritableAndException();

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AWritableSocketWhoseDeferredErrorCannotBeReadIsRefusedWithTheLookupsErrno)
{
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetGetSockOptFails();

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ENOTSOCK
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AWaitTheStackEndsInTheExceptionSetCarriesThePendingSocketError)
{
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetSelectSignalsException();
    LwipSocketsFake_SetSocketError(ECONNRESET);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ECONNRESET
    );
}

TEST(SolidSyslogLwipSocketTcpStream, ARepeatedRefusalIsReportedOnce)
{
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());
    CHECK_FALSE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogLwipSocketTcpStream, ADifferentFailureInTheSameRunIsReported)
{
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);
    CHECK_FALSE(Open());
    LwipSocketsFake_SetConnectResult(-1, ENOBUFS);

    CHECK_FALSE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_NOT_STARTED, ErrorHandlerFake_LastDetail());
}

TEST(SolidSyslogLwipSocketTcpStream, TheSameRefusalIsReportedAgainAfterAConnectionInBetween)
{
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);
    CHECK_FALSE(Open());
    LwipSocketsFake_SetConnectResult(0, 0);
    CHECK_TRUE(Open());
    SolidSyslogStream_Close(stream);
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogLwipSocketTcpStream, TheSameRefusalIsNotReportedAgainAfterAConnectionAbandonedAbove)
{
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);
    CHECK_FALSE(Open());
    LwipSocketsFake_SetConnectResult(0, 0);
    CHECK_TRUE(Open());
    SolidSyslogStream_OpenAbandoned(stream);
    SolidSyslogStream_Close(stream);
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogLwipSocketTcpStream, ADestinationThatRefusesImmediatelyIsReportedAsRefused)
{
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    LONGS_EQUAL(0U, LwipSocketsFake_SelectCallCount());
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ECONNREFUSED
    );
}

TEST(SolidSyslogLwipSocketTcpStream, ADestinationTheStackGaveUpOnIsReportedAsRefused)
{
    LwipSocketsFake_SetConnectResult(-1, ETIMEDOUT);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ETIMEDOUT
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AStackThatWillNotStartTheAttemptIsALocalFailure)
{
    LwipSocketsFake_SetConnectResult(-1, ENOBUFS);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_NOT_STARTED,
        ENOBUFS
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AStackWithNoSocketToGiveIsReportedAndNothingIsAttempted)
{
    LwipSocketsFake_SetSocketResult(-1);

    CHECK_FALSE(Open());

    LONGS_EQUAL(0U, LwipSocketsFake_ConnectCallCount());
    LONGS_EQUAL(0U, LwipSocketsFake_CloseCallCount());
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_ENDPOINT_UNAVAILABLE,
        ENFILE
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AConnectThatFailsLeavesNoSocketOpen)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, OpeningAStreamThatIsAlreadyOpenIsRefusedAndReported)
{
    (void) Open();
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_TCP_STREAM_ERROR_ALREADY_OPEN
    );
}

TEST(SolidSyslogLwipSocketTcpStream, OpeningAStreamThatIsAlreadyOpenLeavesTheSocketItHoldsUntouched)
{
    (void) Open();

    (void) Open();

    CALLED_FAKE(LwipSocketsFake_Socket, ONCE);
    CALLED_FAKE(LwipSocketsFake_Close, NEVER);
}

TEST(SolidSyslogLwipSocketTcpStream, AConnectBudgetThatExpiresLeavesNoSocketOpen)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetSelectResult(0);

    CHECK_FALSE(Open());

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, ADeferredErrorLeavesNoSocketOpen)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    LwipSocketsFake_SetConnectResult(-1, EINPROGRESS);
    LwipSocketsFake_SetSocketError(ECONNREFUSED);

    CHECK_FALSE(Open());

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, SendWritesTheWholePayloadToTheOpenSocket)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());

    CHECK_TRUE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(1U, LwipSocketsFake_SendCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, LwipSocketsFake_LastSendSocket());
    MEMCMP_EQUAL(TEST_PAYLOAD, LwipSocketsFake_LastSendPayload(), TEST_PAYLOAD_SIZE);
    LONGS_EQUAL(TEST_PAYLOAD_SIZE, LwipSocketsFake_LastSendSize());
    LONGS_EQUAL(0, LwipSocketsFake_LastSendFlags());
}

TEST(SolidSyslogLwipSocketTcpStream, AShortWriteIsTakenAsADeadConnectionAndClosesIt)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetSendResult((ssize_t) TEST_PAYLOAD_SIZE - 1, 0);

    CHECK_FALSE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, ASendTheStackRefusesIsTakenAsADeadConnectionAndClosesIt)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetSendResult(-1, ECONNRESET);

    CHECK_FALSE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, SendRefusesTheRecordWhenThePeerHasClosedItsEnd)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetRecvResult(0, 0);

    CHECK_FALSE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(0U, LwipSocketsFake_SendCallCount());
    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, SendRefusesTheRecordWhenTheStackReportsAFault)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetRecvResult(-1, ECONNRESET);

    CHECK_FALSE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(0U, LwipSocketsFake_SendCallCount());
    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, SendLeavesWhatThePeerSentForAReadToCollect)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetRecvPayload(TEST_PAYLOAD);
    char buffer[64] = {};

    CHECK_TRUE(SolidSyslogStream_Send(stream, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(TEST_PAYLOAD_SIZE, SolidSyslogStream_Read(stream, buffer, sizeof(buffer)));
    MEMCMP_EQUAL(TEST_PAYLOAD, buffer, TEST_PAYLOAD_SIZE);
}

TEST(SolidSyslogLwipSocketTcpStream, ReadAnswersTheBytesThePeerSent)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetRecvPayload(TEST_PAYLOAD);
    char buffer[64] = {};

    LONGS_EQUAL(TEST_PAYLOAD_SIZE, SolidSyslogStream_Read(stream, buffer, sizeof(buffer)));

    LONGS_EQUAL(1U, LwipSocketsFake_RecvCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, LwipSocketsFake_LastRecvSocket());
    LONGS_EQUAL(sizeof(buffer), LwipSocketsFake_LastRecvSize());
    LONGS_EQUAL(0, LwipSocketsFake_LastRecvFlags());
    MEMCMP_EQUAL(TEST_PAYLOAD, buffer, TEST_PAYLOAD_SIZE);
}

TEST(SolidSyslogLwipSocketTcpStream, ReadAnswersZeroWhenThereIsNothingToReadAndKeepsTheConnection)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetRecvResult(-1, EWOULDBLOCK);
    char buffer[64] = {};

    LONGS_EQUAL(0, SolidSyslogStream_Read(stream, buffer, sizeof(buffer)));

    LONGS_EQUAL(0U, LwipSocketsFake_CloseCallCount());
}

TEST(SolidSyslogLwipSocketTcpStream, ReadTearsTheConnectionDownWhenThePeerClosedIt)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetRecvResult(0, 0);
    char buffer[64] = {};

    LONGS_EQUAL(-1, SolidSyslogStream_Read(stream, buffer, sizeof(buffer)));

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, ReadTearsTheConnectionDownWhenTheStackReportsAFault)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetRecvResult(-1, ECONNRESET);
    char buffer[64] = {};

    LONGS_EQUAL(-1, SolidSyslogStream_Read(stream, buffer, sizeof(buffer)));

    LONGS_EQUAL(1U, LwipSocketsFake_CloseCallCount());
}

// lwip_recv answers a zero-length read with 0 while bytes the peer sent are
// still queued, which is not a peer that has closed.
TEST(SolidSyslogLwipSocketTcpStream, ReadOfNoBytesAnswersZeroAndKeepsTheConnection)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());
    LwipSocketsFake_SetRecvPayload(TEST_PAYLOAD);
    char buffer[1] = {};

    LONGS_EQUAL(0, SolidSyslogStream_Read(stream, buffer, 0U));

    LONGS_EQUAL(0U, LwipSocketsFake_CloseCallCount());
}

TEST(SolidSyslogLwipSocketTcpStream, CloseWithNothingOpenClosesNoDescriptor)
{
    SolidSyslogStream_Close(stream);

    LONGS_EQUAL(0U, LwipSocketsFake_CloseCallCount());
}

TEST(SolidSyslogLwipSocketTcpStream, CloseReleasesTheSocket)
{
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(Open());

    SolidSyslogStream_Close(stream);

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketTcpStream, VersionIsZeroBecauseAPlainSocketHasNothingThatMoves)
{
    LONGS_EQUAL(0U, SolidSyslogStream_Version(stream));
}

TEST(SolidSyslogLwipSocketTcpStream, OpenTurnsOffCoalescingAndTurnsOnKeepalive)
{
    CHECK_TRUE(Open());

    CHECK_TRUE(LwipSocketsFake_SockOptWasSetTo(IPPROTO_TCP, TCP_NODELAY, 1));
    CHECK_TRUE(LwipSocketsFake_SockOptWasSetTo(SOL_SOCKET, SO_KEEPALIVE, 1));
}

TEST(SolidSyslogLwipSocketTcpStream, ARefusedSocketOptionIsReportedAndTheConnectionStillOpens)
{
    LwipSocketsFake_SetSockOptRefuses(IPPROTO_TCP, TCP_NODELAY);

    CHECK_TRUE(Open());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_OPTION_REFUSED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_SOCKET_OPTION_REFUSED
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AConnectThatFailsReportsOnlyTheConnectFailure)
{
    LwipSocketsFake_SetSockOptRefusesEverything();
    LwipSocketsFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(Open());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ECONNREFUSED
    );
}

TEST(SolidSyslogLwipSocketTcpStream, AStackThatRefusesEveryOptionStillReportsOnlyOnce)
{
    LwipSocketsFake_SetSockOptRefusesEverything();

    CHECK_TRUE(Open());

    LONGS_EQUAL(ONCE, ErrorHandlerFake_HandleCallCount());
}

TEST(SolidSyslogLwipSocketTcpStream, TheErrorSourceNamesItsDetailsThroughTcpStreamErrors)
{
    CHECK(SolidSyslogTcpStreamErrors_Name == SolidSyslogLwipSocketTcpStreamErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogLwipSocketTcpStreamPool)
{
    struct SolidSyslogStream* pooled[SOLIDSYSLOG_TCP_STREAM_POOL_SIZE] = {};
    struct SolidSyslogStream* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogLwipSocketTcpStream_Destroy(handle);
            }
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogLwipSocketTcpStream_Create(&config);
        }
    }
};

// clang-format on

TEST(SolidSyslogLwipSocketTcpStreamPool, DestroyClosesASocketTheStreamStillHoldsOpen)
{
    pooled[0] = SolidSyslogLwipSocketTcpStream_Create(&config);
    struct SolidSyslogAddress* address = SolidSyslogLwipSocketAddress_Create();
    LwipSocketsFake_Reset();
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(SolidSyslogStream_Open(pooled[0], address));

    SolidSyslogLwipSocketTcpStream_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    SolidSyslogLwipSocketAddress_Destroy(address);
}

TEST(SolidSyslogLwipSocketTcpStreamPool, FillingPoolThenOverflowReturnsTheNullStream)
{
    FillPool();

    overflow = SolidSyslogLwipSocketTcpStream_Create(&config);

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), overflow);
}

TEST(SolidSyslogLwipSocketTcpStreamPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogLwipSocketTcpStream_Create(&config);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogLwipSocketTcpStreamPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogLwipSocketTcpStream_Create(&config);

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipSocketTcpStreamPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogLwipSocketTcpStream_Create(&config);

    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogLwipSocketTcpStreamPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogLwipSocketTcpStream_Create(&config);
    ConfigLockFake_Install();

    SolidSyslogLwipSocketTcpStream_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipSocketTcpStreamPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogLwipSocketTcpStream_Destroy((struct SolidSyslogStream*) &stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogLwipSocketTcpStreamPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogLwipSocketTcpStream_Destroy((struct SolidSyslogStream*) &stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_TCP_STREAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogLwipSocketTcpStreamPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogLwipSocketTcpStream_Create(&config);
    SolidSyslogLwipSocketTcpStream_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogLwipSocketTcpStream_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketTcpStreamErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_TCP_STREAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogLwipSocketTcpStreamPool, SendingAfterDestroyIsASafeNoOp)
{
    struct SolidSyslogStream* stale = SolidSyslogLwipSocketTcpStream_Create(&config);
    SolidSyslogLwipSocketTcpStream_Destroy(stale);
    LwipSocketsFake_Reset();

    CHECK_TRUE(SolidSyslogStream_Send(stale, TEST_PAYLOAD, TEST_PAYLOAD_SIZE));

    LONGS_EQUAL(0U, LwipSocketsFake_SendCallCount());
}
