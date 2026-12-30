#include <netinet/in.h>
#include <stddef.h>
#include <sys/socket.h>
#include <array>
#include <cerrno>
#include <cstdint>

#include "CppUTest/TestHarness.h"
#include "DatagramFake.h"
#include "ErrorHandlerFake.h"
#include "SocketFake.h"
#include "SolidSyslogDatagram.h"
#include "SolidSyslogEndpoint.h"
#include "SolidSyslogEndpointHost.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogFormatter.h"
#include "SolidSyslogPosixResolver.h"
#include "SolidSyslogPosixAddress.h"
#include "SolidSyslogPosixDatagram.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSender.h"
#include "SolidSyslogSenderCategories.h"
#include "SolidSyslogSenderDefinition.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogUdpSender.h"
#include "SolidSyslogUdpSenderErrors.h"
#include "SolidSyslogError.h"
#include "TestUtils.h"

using namespace CososoTesting;

class TEST_SolidSyslogUdpSenderRetry_DoubleOversizeDoesNotSendThird_Test;
class TEST_SolidSyslogUdpSenderRetry_FailureOnRecordThatFitsDoesNotRetry_Test;
class TEST_SolidSyslogUdpSenderRetry_OversizeQueriesMaxPayloadAndRetries_Test;
class TEST_SolidSyslogUdpSenderRetry_SuccessfulSendDoesNotQueryMaxPayload_Test;
class TEST_SolidSyslogUdpSenderRetry_ZeroMaxPayloadSkipsRetrySend_Test;

// clang-format off
static const char* const TEST_MESSAGE          = "hello";
static const size_t      TEST_MESSAGE_LEN      = 5;
static const char* const TEST_DEFAULT_HOST     = "127.0.0.1";
static const int         TEST_DEFAULT_PORT     = 514;
static const int         TEST_ALTERNATE_PORT   = 9999;
static const size_t      TEST_MAX_MESSAGE_SIZE = SOLIDSYSLOG_MAX_MESSAGE_SIZE;
// clang-format on

/* Longer than the IPv4 unknown-path payload, so a failed send of it could be
 * read as oversize. */
static const size_t TEST_LONG_RECORD_SIZE = 1000;

static int GetDefaultPort()
{
    return TEST_DEFAULT_PORT;
}

static int GetAlternatePort()
{
    return TEST_ALTERNATE_PORT;
}

static const char* GetDefaultHost()
{
    return TEST_DEFAULT_HOST;
}

static int SpyGetHostCallCount;

static const char* SpyGetHost()
{
    SpyGetHostCallCount++;
    return TEST_DEFAULT_HOST;
}

static int SpyGetPortCallCount;

static int SpyGetPort()
{
    SpyGetPortCallCount++;
    return TEST_DEFAULT_PORT;
}

// Endpoint stubs - file-scope because TestEndpoint is a free function that
// the sender invokes via udp->config.Endpoint(). Tests mutate these globals
// between Sends to drive endpoint-changed and callback-spy scenarios; the
// TEST_BASE resets them in setup so groups don't leak state between tests.
static const char* (*endpointGetHost)() = GetDefaultHost;
static int (*endpointGetPort)() = GetDefaultPort;
static uint32_t endpointVersion = 0U;
static void* endpointContext;
static void* endpointVersionContext;

static void TestEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    endpointContext = context;
    SolidSyslogEndpointHost_String(endpoint->Host, endpointGetHost(), SOLIDSYSLOG_MAX_HOST_SIZE);
    endpoint->Port = (uint16_t) endpointGetPort();
}

static uint32_t TestEndpointVersion(void* context) // NOLINT(modernize-use-trailing-return-type)
{
    endpointVersionContext = context;
    return endpointVersion;
}

/* Shared fixture for every UdpSender test group. Lifts the SocketFake reset,
 * endpoint-stub reset, resolver/datagram create+destroy, and the Send helpers
 * out of every group. Derived groups choose between PosixDatagram (real) and
 * DatagramFake (Retry-only) and add any group-specific state. */
// clang-format off
TEST_BASE(UdpSenderTestBase)
{
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogDatagram* datagram = nullptr;
    struct SolidSyslogAddress*  address  = nullptr;
    SolidSyslogUdpSenderConfig  config{};
    struct SolidSyslogSender*   sender = nullptr;

    static void resetEndpointStubs()
    {
        endpointGetHost     = GetDefaultHost;
        endpointGetPort     = GetDefaultPort;
        endpointVersion        = 0;
        endpointContext        = nullptr;
        endpointVersionContext = nullptr;
        SpyGetHostCallCount    = 0;
        SpyGetPortCallCount = 0;
    }

    void setupFakesWithPosixDatagram()
    {
        SocketFake_Reset();
        resetEndpointStubs();
        resolver = SolidSyslogPosixResolver_Create();
        datagram = SolidSyslogPosixDatagram_Create();
        address  = SolidSyslogPosixAddress_Create();
        config   = {resolver, datagram, address, TestEndpoint, TestEndpointVersion, nullptr};
    }

    void setupFakesWithDatagramFake()
    {
        SocketFake_Reset();
        resetEndpointStubs();
        resolver = SolidSyslogPosixResolver_Create();
        datagram = DatagramFake_Create();
        address  = SolidSyslogPosixAddress_Create();
        config   = {resolver, datagram, address, TestEndpoint, TestEndpointVersion, nullptr};
    }

    void teardownFakesWithPosixDatagram() const
    {
        SolidSyslogPosixAddress_Destroy(address);
        SolidSyslogPosixDatagram_Destroy(datagram);
        SolidSyslogPosixResolver_Destroy(resolver);
    }

    void teardownFakesWithDatagramFake() const
    {
        SolidSyslogPosixAddress_Destroy(address);
        DatagramFake_Destroy(datagram);
        SolidSyslogPosixResolver_Destroy(resolver);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- many test bodies intentionally discard the return
    bool Send() const
    {
        return Send(TEST_MESSAGE, TEST_MESSAGE_LEN);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- many test bodies intentionally discard the return
    bool Send(const void* buffer, size_t size) const
    {
        return SolidSyslogSender_Send(sender, buffer, size);
    }
};

// clang-format on

// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSender, UdpSenderTestBase)
{
    void setup() override
    {
        setupFakesWithPosixDatagram();
        sender = SolidSyslogUdpSender_Create(&config);
    }

    void teardown() override
    {
        SolidSyslogUdpSender_Destroy(sender);
        teardownFakesWithPosixDatagram();
    }
};

// clang-format on

TEST(SolidSyslogUdpSender, CreateDestroyWorksWithoutCrashing)
{
}

TEST(SolidSyslogUdpSender, CreateDoesNotOpenSocket)
{
    CALLED_FAKE(SocketFake_Socket, NEVER);
}

TEST(SolidSyslogUdpSender, SendReturnsTrueOnSuccess)
{
    CHECK_TRUE(Send());
}

TEST(SolidSyslogUdpSender, EndpointCallbacksReceiveEndpointContext)
{
    int context = 0;
    SolidSyslogUdpSender_Destroy(sender);
    config.EndpointContext = &context;
    sender = SolidSyslogUdpSender_Create(&config);
    Send();
    POINTERS_EQUAL(&context, endpointContext);
    POINTERS_EQUAL(&context, endpointVersionContext);
}

TEST(SolidSyslogUdpSender, SendReturnsFalseOnSendtoFailure)
{
    SocketFake_SetSendtoFails(true);
    CHECK_FALSE(Send());
}

TEST(SolidSyslogUdpSender, SingleSendResultsInOneSendtoCall)
{
    Send();
    CALLED_FAKE(SocketFake_Sendto, ONCE);
}

TEST(SolidSyslogUdpSender, SendtoReceivesBuffer)
{
    Send();
    STRCMP_EQUAL(TEST_MESSAGE, SocketFake_LastBufAsString());
}

TEST(SolidSyslogUdpSender, SendtoCalledWithDefaultPort)
{
    Send();
    LONGS_EQUAL(TEST_DEFAULT_PORT, SocketFake_LastPort());
}

TEST(SolidSyslogUdpSender, MaxMessageSizeTransmittedWithoutTruncation)
{
    std::array<char, TEST_MAX_MESSAGE_SIZE> buffer{};
    buffer.fill('A');
    Send(buffer.data(), buffer.size());
    LONGS_EQUAL(TEST_MAX_MESSAGE_SIZE, SocketFake_LastLen());
    MEMCMP_EQUAL(buffer.data(), SocketFake_LastBuf(), TEST_MAX_MESSAGE_SIZE);
}

TEST(SolidSyslogUdpSender, SendtoCalledWithFlagsZero)
{
    Send();
    LONGS_EQUAL(0, SocketFake_LastFlags());
}

TEST(SolidSyslogUdpSender, SendtoCalledWithAddressFamilyAF_INET)
{
    Send();
    LONGS_EQUAL(AF_INET, SocketFake_LastAddrFamily());
}

TEST(SolidSyslogUdpSender, SendtoCalledWithDefaultHost)
{
    Send();
    STRCMP_EQUAL(TEST_DEFAULT_HOST, SocketFake_LastAddrAsString());
}

TEST(SolidSyslogUdpSender, SendtoCalledWithAddrlenOfSockaddrIn)
{
    Send();
    LONGS_EQUAL(sizeof(struct sockaddr_in), SocketFake_LastAddrLen());
}

TEST(SolidSyslogUdpSender, FirstSendOpensDatagramSocket)
{
    Send();
    CALLED_FAKE(SocketFake_Socket, ONCE);
    LONGS_EQUAL(AF_INET, SocketFake_SocketDomain());
    LONGS_EQUAL(SOCK_DGRAM, SocketFake_SocketType());
}

TEST(SolidSyslogUdpSender, FirstSendResolves)
{
    Send();
    CALLED_FAKE(SocketFake_GetAddrInfo, ONCE);
}

TEST(SolidSyslogUdpSender, SecondSendDoesNotReopenSocket)
{
    Send();
    Send();
    CALLED_FAKE(SocketFake_Socket, ONCE);
}

TEST(SolidSyslogUdpSender, SecondSendDoesNotResolve)
{
    Send();
    Send();
    CALLED_FAKE(SocketFake_GetAddrInfo, ONCE);
}

TEST(SolidSyslogUdpSender, SendtoCalledWithSocketFd)
{
    Send();
    LONGS_EQUAL(SocketFake_SocketFd(), SocketFake_LastSendtoFd());
}

TEST(SolidSyslogUdpSender, DisconnectAfterSendClosesSocket)
{
    Send();
    SolidSyslogSender_Disconnect(sender);
    CALLED_FAKE(SocketFake_Close, ONCE);
}

TEST(SolidSyslogUdpSender, DisconnectIsIdempotent)
{
    Send();
    SolidSyslogSender_Disconnect(sender);
    SolidSyslogSender_Disconnect(sender);
    CALLED_FAKE(SocketFake_Close, ONCE);
}

TEST(SolidSyslogUdpSender, SendAfterDisconnectReopensSocket)
{
    Send();
    SolidSyslogSender_Disconnect(sender);
    Send();
    CALLED_FAKE(SocketFake_Socket, TWICE);
}

TEST(SolidSyslogUdpSender, SendAfterDisconnectResolves)
{
    Send();
    SolidSyslogSender_Disconnect(sender);
    Send();
    CALLED_FAKE(SocketFake_GetAddrInfo, TWICE);
}

TEST(SolidSyslogUdpSender, DisconnectWithoutSendDoesNotClose)
{
    SolidSyslogSender_Disconnect(sender);
    CALLED_FAKE(SocketFake_Close, NEVER);
}

TEST(SolidSyslogUdpSender, EndpointVersionChangeBetweenSendsTriggersReconnect)
{
    Send();
    endpointVersion = 1;
    Send();
    CALLED_FAKE(SocketFake_Socket, TWICE);
}

TEST(SolidSyslogUdpSender, EndpointVersionChangeUsesNewPortOnReconnect)
{
    Send();
    endpointVersion = 1;
    endpointGetPort = GetAlternatePort;
    Send();
    LONGS_EQUAL(TEST_ALTERNATE_PORT, SocketFake_LastPort());
}

TEST(SolidSyslogUdpSender, ZeroLengthSendPassesThrough)
{
    Send(TEST_MESSAGE, 0);
    CALLED_FAKE(SocketFake_Sendto, ONCE);
    LONGS_EQUAL(0, SocketFake_LastLen());
}

TEST(SolidSyslogUdpSender, TheErrorSourceNamesItsDetailsThroughUdpSenderErrors)
{
    CHECK(SolidSyslogUdpSenderErrors_Name == SolidSyslogUdpSenderErrorSource.DetailName);
}

// Destroy tests manage their own sender lifetime - base teardown does
// not call SolidSyslogUdpSender_Destroy because tests already did.
// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSenderDestroy, UdpSenderTestBase)
{
    void setup() override
    {
        setupFakesWithPosixDatagram();
    }

    void teardown() override
    {
        teardownFakesWithPosixDatagram();
    }

    void CreateAndDestroy() const
    {
        struct SolidSyslogSender* localSender = SolidSyslogUdpSender_Create(&config);
        SolidSyslogUdpSender_Destroy(localSender);
    }
};

// clang-format on

TEST(SolidSyslogUdpSenderDestroy, DestroyWithoutSendDoesNotClose)
{
    CreateAndDestroy();
    CALLED_FAKE(SocketFake_Close, NEVER);
}

TEST(SolidSyslogUdpSenderDestroy, DestroyAfterSendClosesSocket)
{
    sender = SolidSyslogUdpSender_Create(&config);
    Send();
    SolidSyslogUdpSender_Destroy(sender);
    CALLED_FAKE(SocketFake_Close, ONCE);
    LONGS_EQUAL(SocketFake_SocketFd(), SocketFake_LastClosedFd());
}

TEST(SolidSyslogUdpSenderDestroy, DestroyAfterDisconnectDoesNotDoubleClose)
{
    sender = SolidSyslogUdpSender_Create(&config);
    Send();
    SolidSyslogSender_Disconnect(sender);
    SolidSyslogUdpSender_Destroy(sender);
    CALLED_FAKE(SocketFake_Close, ONCE);
}

TEST(SolidSyslogUdpSenderDestroy, UseAfterDestroyIsCrashSafeViaNullSenderVtable)
{
    /* After Destroy the slot's abstract-base vtable is the shared NullSender's, so
     * calling Send/Disconnect through the stale handle is a safe no-op rather than a
     * NULL-fn-pointer crash. NullSender.Send returns true (drop-on-floor). */
    struct SolidSyslogSender* destroyed = SolidSyslogUdpSender_Create(&config);
    SolidSyslogUdpSender_Destroy(destroyed);
    CHECK_TRUE(SolidSyslogSender_Send(destroyed, "x", 1));
    SolidSyslogSender_Disconnect(destroyed);
}

TEST(SolidSyslogUdpSenderDestroy, SimpleScenario)
{
    sender = SolidSyslogUdpSender_Create(&config);
    Send();
    SolidSyslogUdpSender_Destroy(sender);

    CALLED_FAKE(SocketFake_Socket, ONCE);
    LONGS_EQUAL(AF_INET, SocketFake_SocketDomain());
    LONGS_EQUAL(SOCK_DGRAM, SocketFake_SocketType());
    CALLED_FAKE(SocketFake_Sendto, ONCE);
    LONGS_EQUAL(AF_INET, SocketFake_LastAddrFamily());
    LONGS_EQUAL(TEST_DEFAULT_PORT, SocketFake_LastPort());
    CALLED_FAKE(SocketFake_Close, ONCE);
}

TEST(SolidSyslogUdpSenderDestroy, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogSender stranger = {};

    SolidSyslogUdpSender_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_UDP_SENDER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogUdpSenderDestroy, DestroyingAHandleTwiceReportsTheSecond)
{
    struct SolidSyslogSender* localSender = SolidSyslogUdpSender_Create(&config);
    SolidSyslogUdpSender_Destroy(localSender);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogUdpSender_Destroy(localSender);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_UDP_SENDER_ERROR_UNKNOWN_DESTROY
    );
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSenderConfig, UdpSenderTestBase)
{
    void setup() override
    {
        setupFakesWithPosixDatagram();
        sender = SolidSyslogUdpSender_Create(&config);
    }

    void teardown() override
    {
        SolidSyslogUdpSender_Destroy(sender);
        teardownFakesWithPosixDatagram();
    }
};

// clang-format on

TEST(SolidSyslogUdpSenderConfig, GetPortCalledOnFirstSend)
{
    endpointGetPort = SpyGetPort;
    CALLED_FUNCTION(SpyGetPort, NEVER);
    Send();
    CALLED_FUNCTION(SpyGetPort, ONCE);
}

TEST(SolidSyslogUdpSenderConfig, GetPortNotCalledOnSecondSend)
{
    endpointGetPort = SpyGetPort;
    Send();
    Send();
    CALLED_FUNCTION(SpyGetPort, ONCE);
}

TEST(SolidSyslogUdpSenderConfig, SendtoCalledWithConfiguredPort)
{
    endpointGetPort = GetAlternatePort;
    Send();
    LONGS_EQUAL(TEST_ALTERNATE_PORT, SocketFake_LastPort());
}

TEST(SolidSyslogUdpSenderConfig, GetHostCalledOnFirstSend)
{
    endpointGetHost = SpyGetHost;
    CALLED_FUNCTION(SpyGetHost, NEVER);
    Send();
    CALLED_FUNCTION(SpyGetHost, ONCE);
}

TEST(SolidSyslogUdpSenderConfig, GetHostNotCalledOnSecondSend)
{
    endpointGetHost = SpyGetHost;
    Send();
    Send();
    CALLED_FUNCTION(SpyGetHost, ONCE);
}

TEST(SolidSyslogUdpSenderConfig, GetAddrInfoCalledWithHostnameFromGetHost)
{
    endpointGetHost = SpyGetHost;
    Send();
    CALLED_FAKE(SocketFake_GetAddrInfo, ONCE);
    STRCMP_EQUAL(TEST_DEFAULT_HOST, SocketFake_LastGetAddrInfoHostname());
}

TEST(SolidSyslogUdpSenderConfig, SendtoCalledWithResolvedAddress)
{
    Send();
    STRCMP_EQUAL(TEST_DEFAULT_HOST, SocketFake_LastAddrAsString());
}

// Failure tests defer sender creation so fault flags can be set first
// (resolver/datagram allocation doesn't trigger fakes; sockets are hit
// at Send time).
// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSenderFailure, UdpSenderTestBase)
{
    std::array<char, TEST_LONG_RECORD_SIZE> longRecord{};

    void setup() override
    {
        setupFakesWithPosixDatagram();
    }

    void teardown() override
    {
        SolidSyslogUdpSender_Destroy(sender);
        teardownFakesWithPosixDatagram();
    }

    void CreateSender()
    {
        sender = SolidSyslogUdpSender_Create(&config);
    }

    void CreateSenderWhoseFirstConnectIsRefused()
    {
        SocketFake_SetConnectFailsWithErrno(ENETUNREACH);
        CreateSender();
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of the send after it discards the return
    bool SendLongRecord() const
    {
        return Send(longRecord.data(), longRecord.size());
    }
};

// clang-format on

TEST(SolidSyslogUdpSenderFailure, SendReturnsFalseWhenResolverFails)
{
    SocketFake_SetGetAddrInfoFails(true);
    CreateSender();
    CHECK_FALSE(Send());
}

TEST(SolidSyslogUdpSenderFailure, SendReturnsFalseWhenSocketFails)
{
    SocketFake_SetSocketFails(true);
    CreateSender();
    CHECK_FALSE(Send());
}

TEST(SolidSyslogUdpSenderFailure, SendDoesNotCallSendtoWhenResolverFailed)
{
    SocketFake_SetGetAddrInfoFails(true);
    CreateSender();
    Send();
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogUdpSenderFailure, SendReturnsTrueWhenResolverAndSocketSucceed)
{
    CreateSender();
    CHECK_TRUE(Send());
}

TEST(SolidSyslogUdpSenderFailure, SendRecoversAfterTransientResolveFailure)
{
    SocketFake_SetGetAddrInfoFails(true);
    CreateSender();
    CHECK_FALSE(Send());
    SocketFake_SetGetAddrInfoFails(false);
    CHECK_TRUE(Send());
}

TEST(SolidSyslogUdpSenderFailure, ASendThatFailsBeforeTheSocketConnectsIsNotReadAsOversize)
{
    CreateSenderWhoseFirstConnectIsRefused();
    CHECK_FALSE(SendLongRecord());
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogUdpSenderFailure, ARecordKeptAfterARefusedConnectGoesOutWholeOnTheNextSend)
{
    CreateSenderWhoseFirstConnectIsRefused();
    SendLongRecord();

    SendLongRecord();

    CALLED_FAKE(SocketFake_Sendto, ONCE);
    LONGS_EQUAL(longRecord.size(), SocketFake_LastLen());
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSenderDatagramDoesNotOpen, UdpSenderTestBase)
{
    void setup() override
    {
        setupFakesWithDatagramFake();
        DatagramFake_SetOpenFails(datagram, true);
        sender = SolidSyslogUdpSender_Create(&config);
    }

    void teardown() override
    {
        SolidSyslogUdpSender_Destroy(sender);
        teardownFakesWithDatagramFake();
    }
};

// clang-format on

TEST(SolidSyslogUdpSenderDatagramDoesNotOpen, SendReturnsFalse)
{
    CHECK_FALSE(Send());
}

TEST(SolidSyslogUdpSenderDatagramDoesNotOpen, SendDoesNotResolve)
{
    Send();
    CALLED_FAKE(SocketFake_GetAddrInfo, NEVER);
}

TEST(SolidSyslogUdpSenderDatagramDoesNotOpen, SendDoesNotSend)
{
    Send();
    CALLED_FAKE_ON(DatagramFake_Send, datagram, NEVER);
}

#define CALLED_DATAGRAM_SEND(times) CALLED_FAKE_ON(DatagramFake_Send, datagram, times)
#define CALLED_DATAGRAM_MAX_PAYLOAD(times) CALLED_FAKE_ON(DatagramFake_MaxPayload, datagram, times)

// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSenderRetry, UdpSenderTestBase)
{
    void setup() override
    {
        setupFakesWithDatagramFake();
        sender = SolidSyslogUdpSender_Create(&config);
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogUdpSender_Destroy(sender);
        teardownFakesWithDatagramFake();
    }

    void firstSendReturns(enum SolidSyslogDatagramSendResult result) const
    {
        DatagramFake_SetSendResult(datagram, 0, result);
    }

    void retrySendReturns(enum SolidSyslogDatagramSendResult result) const
    {
        DatagramFake_SetSendResult(datagram, 1, result);
    }

    void sendNumberReturns(int callIndex, enum SolidSyslogDatagramSendResult result) const
    {
        DatagramFake_SetSendResult(datagram, callIndex, result);
    }

    void maxPayload(size_t bytes) const
    {
        DatagramFake_SetMaxPayload(datagram, bytes);
    }

    [[nodiscard]] size_t retrySendSize() const
    {
        return DatagramFake_SendSize(datagram, 1);
    }
};

// clang-format on

TEST(SolidSyslogUdpSenderRetry, SuccessfulSendDoesNotQueryMaxPayload)
{
    Send();
    CALLED_DATAGRAM_MAX_PAYLOAD(NEVER);
}

TEST(SolidSyslogUdpSenderRetry, OversizeQueriesMaxPayloadAndRetries)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT);
    maxPayload(3);
    Send();
    CALLED_DATAGRAM_MAX_PAYLOAD(ONCE);
    CALLED_DATAGRAM_SEND(TWICE);
}

TEST(SolidSyslogUdpSenderRetry, OversizeRetryTrimsBufferToMaxPayload)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT);
    maxPayload(3);
    Send();
    LONGS_EQUAL(3, retrySendSize());
}

TEST(SolidSyslogUdpSenderRetry, OversizeRetrySucceedsReturnsTrue)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT);
    maxPayload(3);
    CHECK_TRUE(Send());
}

/* Buffer "ab" + é (0xC3 0xA9): MaxPayload=3 cuts mid-é at the start byte,
 * walk-back drops the partial codepoint and trims to 2 bytes. */
TEST(SolidSyslogUdpSenderRetry, OversizeRetryWalksBackToCodepointBoundary)
{
    const uint8_t payload[] = {0x61, 0x62, 0xC3, 0xA9};
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT);
    maxPayload(3);
    Send(payload, sizeof(payload));
    LONGS_EQUAL(2, retrySendSize());
}

/* Double-OVERSIZE means the datagram refused a record trimmed to its own
 * MaxPayload. Returning false would loop the buffered algorithm forever on
 * an undeliverable, so the record is discarded - and reported - and true
 * lets the caller move on. */
TEST(SolidSyslogUdpSenderRetry, DoubleOversizeReturnsTrueToAvoidPermanentLoop)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(3);
    CHECK_TRUE(Send());
}

TEST(SolidSyslogUdpSenderRetry, DoubleOversizeDoesNotSendThird)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(3);
    Send();
    CALLED_DATAGRAM_SEND(TWICE);
}

TEST(SolidSyslogUdpSenderRetry, DoubleOversizeReportsRecordsLost)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(3);
    Send();
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_SENDER_RECORDS_LOST,
        SOLIDSYSLOG_UDP_SENDER_ERROR_RECORD_TOO_LARGE
    );
}

/* With MaxPayload 0 each record makes one send, so calls 0 and 1 are two
 * records in a row that the path cannot carry. */
TEST(SolidSyslogUdpSenderRetry, RunOfRecordsTooLargeReportsOnlyOnce)
{
    sendNumberReturns(0, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    sendNumberReturns(1, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(0);
    Send();
    Send();
    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogUdpSenderRetry, RecordSentWholeRearmsRecordsLost)
{
    sendNumberReturns(0, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    sendNumberReturns(2, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(0);
    Send();
    Send();
    Send();
    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

/* Every record is refused whole. The first and last cannot be trimmed, so
 * each makes one send; the middle one is trimmed and its retry (call 2) is
 * delivered. */
TEST(SolidSyslogUdpSenderRetry, TrimmedRecordSentRearmsRecordsLost)
{
    sendNumberReturns(0, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    sendNumberReturns(1, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    sendNumberReturns(3, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(0);
    Send();
    maxPayload(3);
    Send();
    maxPayload(0);
    Send();
    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogUdpSenderRetry, ZeroMaxPayloadSkipsRetrySend)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(0);
    Send();
    CALLED_DATAGRAM_SEND(ONCE);
}

/* Trimmed length 0 means the message physically can't fit the path -
 * looping won't help, so the record is discarded and true returned. The
 * Buffered/Service algorithm moves on rather than retrying forever. */
TEST(SolidSyslogUdpSenderRetry, ZeroMaxPayloadReturnsTrueToAvoidPermanentLoop)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(0);
    CHECK_TRUE(Send());
}

TEST(SolidSyslogUdpSenderRetry, ZeroMaxPayloadReportsRecordsLost)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    maxPayload(0);
    Send();
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_SENDER_RECORDS_LOST,
        SOLIDSYSLOG_UDP_SENDER_ERROR_RECORD_TOO_LARGE
    );
}

/* Retry sendto failing with non-OVERSIZE error (e.g. ECONNREFUSED on
 * connected UDP) is a TRANSIENT condition - return false so the
 * Buffered/Service algorithm keeps the message for retry. */
TEST(SolidSyslogUdpSenderRetry, RetryFailedNonOversizeReturnsFalse)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED);
    maxPayload(3);
    CHECK_FALSE(Send());
}

/* A transient failure keeps the record, so it is not a loss: the only report
 * is the delivery-health edge. */
TEST(SolidSyslogUdpSenderRetry, RetryFailedNonOversizeDoesNotReportRecordsLost)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED);
    maxPayload(3);
    Send();
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_SENDER_DELIVERY_FAILED,
        SOLIDSYSLOG_UDP_SENDER_ERROR_DELIVERY_FAILED
    );
}

TEST(SolidSyslogUdpSenderRetry, MaxPayloadLargerThanMessageCapsTrimToMessageSize)
{
    /* MaxPayload > size can happen when the kernel reports EMSGSIZE for
     * a transient reason but the path MTU it surfaces is larger than
     * the original message. The trim must cap at the message size to
     * avoid reading past the buffer. */
    const uint8_t payload[] = {0x61, 0x62, 0x63};
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT);
    maxPayload(9999);
    Send(payload, sizeof(payload));
    LONGS_EQUAL(sizeof(payload), retrySendSize());
}

/* A platform whose stack cannot distinguish an over-large datagram reports
 * FAILED for one, which the contract permits. The record is still too big for
 * the path, so it is trimmed and retried rather than lost. */
TEST(SolidSyslogUdpSenderRetry, FailureLargerThanMaxPayloadTrimsAndRetries)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED);
    retrySendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT);
    maxPayload(3);
    Send();
    CALLED_DATAGRAM_SEND(TWICE);
    LONGS_EQUAL(3, retrySendSize());
}

/* A MaxPayload of zero says the implementation cannot report what the path
 * carries, not that nothing fits. Inferring oversize from it would turn every
 * ordinary send failure into a trimmed retry, and a trim to zero bytes is
 * swallowed as SENT - so the failure would be reported as a delivery. */
TEST(SolidSyslogUdpSenderRetry, FailureWithUnknownMaxPayloadIsNotOversize)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED);
    maxPayload(0);
    CHECK_FALSE(Send());
    CALLED_DATAGRAM_SEND(ONCE);
}

TEST(SolidSyslogUdpSenderRetry, FailureOnRecordThatFitsDoesNotRetry)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED);
    maxPayload(TEST_MESSAGE_LEN);
    Send();
    CALLED_DATAGRAM_SEND(ONCE);
    CALLED_DATAGRAM_MAX_PAYLOAD(ONCE);
}

TEST(SolidSyslogUdpSenderRetry, NonOversizeFailureReturnsFalse)
{
    firstSendReturns(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED);
    CHECK_FALSE(Send());
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSenderBadSetup, UdpSenderTestBase)
{
    int sentinel = 0;

    void setup() override
    {
        setupFakesWithPosixDatagram();
        ErrorHandlerFake_Install(&sentinel);
    }

    void teardown() override
    {
        SolidSyslogUdpSender_Destroy(sender);
        teardownFakesWithPosixDatagram();
    }
};

// clang-format on

TEST(SolidSyslogUdpSenderBadSetup, CreateWithNullConfigReportsError)
{
    SolidSyslogUdpSender_Create(nullptr);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_UDP_SENDER_ERROR_NULL_CONFIG
    );
}

TEST(SolidSyslogUdpSenderBadSetup, SendOnBadSetupSenderReturnsTrue)
{
    sender = SolidSyslogUdpSender_Create(nullptr);
    CHECK_TRUE(Send());
}

TEST(SolidSyslogUdpSenderBadSetup, DisconnectOnBadSetupSenderDoesNotCrash)
{
    sender = SolidSyslogUdpSender_Create(nullptr);
    SolidSyslogSender_Disconnect(sender);
}

TEST(SolidSyslogUdpSenderBadSetup, CreateWithNullResolverReportsError)
{
    config.Resolver = nullptr;
    SolidSyslogUdpSender_Create(&config);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_UDP_SENDER_ERROR_NULL_RESOLVER
    );
}

TEST(SolidSyslogUdpSenderBadSetup, CreateWithNullDatagramReportsError)
{
    config.Datagram = nullptr;
    SolidSyslogUdpSender_Create(&config);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_UDP_SENDER_ERROR_NULL_DATAGRAM
    );
}

TEST(SolidSyslogUdpSenderBadSetup, CreateWithNullEndpointReportsError)
{
    config.Endpoint = nullptr;
    SolidSyslogUdpSender_Create(&config);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_UDP_SENDER_ERROR_NULL_ENDPOINT
    );
}

TEST(SolidSyslogUdpSenderBadSetup, CreateWithNullAddressReportsError)
{
    config.Address = nullptr;
    SolidSyslogUdpSender_Create(&config);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_UDP_SENDER_ERROR_NULL_ADDRESS
    );
}

TEST(SolidSyslogUdpSenderBadSetup, NullEndpointVersionIsOptional)
{
    config.EndpointVersion = nullptr;
    sender = SolidSyslogUdpSender_Create(&config);
    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
    CHECK_TRUE(Send());
}

TEST(SolidSyslogUdpSenderBadSetup, SendWithNullBufferReportsErrorAndDoesNotSend)
{
    sender = SolidSyslogUdpSender_Create(&config);
    CHECK_FALSE(Send(nullptr, 5));
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_UDP_SENDER_ERROR_SEND_NULL_BUFFER
    );
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

// Pool tests - prove SOLIDSYSLOG_UDP_SENDER_POOL_SIZE caps live instances
// and overflow falls back to the shared SolidSyslogNullSender. Generic
// pool mechanics (lock counts, per-probe locking, stale-handle warning)
// are covered by SolidSyslogPoolAllocatorTest.cpp.

// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSenderPool, UdpSenderTestBase)
{
    struct SolidSyslogSender* pooled[SOLIDSYSLOG_UDP_SENDER_POOL_SIZE] = {};
    struct SolidSyslogSender* overflow                                  = nullptr;

    void setup() override
    {
        setupFakesWithPosixDatagram();
    }

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogUdpSender_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogUdpSender_Destroy(overflow);
        }
        teardownFakesWithPosixDatagram();
    }

    struct SolidSyslogSender* MakeSender()
    {
        return SolidSyslogUdpSender_Create(&config);
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = MakeSender();
        }
    }
};

// clang-format on

TEST(SolidSyslogUdpSenderPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = MakeSender();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogUdpSenderPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = MakeSender();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_UDP_SENDER_ERROR_POOL_EXHAUSTED
    );
}

// Delivery-health tests - same edge-triggered DeliveryHealthy bit as
// StreamSender, here observing the SolidSyslogDatagram_SendTo result. The
// DatagramFake drives per-call SendTo outcomes; the shared Sender-role
// categories key the events while Source distinguishes the UDP transport.

// clang-format off
TEST_GROUP_BASE(SolidSyslogUdpSenderDeliveryHealth, UdpSenderTestBase)
{
    int sentinel = 0;

    void setup() override
    {
        setupFakesWithDatagramFake();
        sender = SolidSyslogUdpSender_Create(&config);
        ErrorHandlerFake_Install(&sentinel);
    }

    void teardown() override
    {
        SolidSyslogUdpSender_Destroy(sender);
        teardownFakesWithDatagramFake();
    }

    void sendNumberFails(int callIndex) const
    {
        DatagramFake_SetSendResult(datagram, callIndex, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED);
    }

    /* Refused for size on a path that cannot carry any of it, so the record
     * is discarded. */
    void sendNumberIsTooLarge(int callIndex) const
    {
        DatagramFake_SetSendResult(datagram, callIndex, SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE);
        DatagramFake_SetMaxPayload(datagram, 0);
    }
};

// clang-format on

TEST(SolidSyslogUdpSenderDeliveryHealth, FirstFailingSendReportsDeliveryFailed)
{
    sendNumberFails(0);
    Send();
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_SENDER_DELIVERY_FAILED,
        SOLIDSYSLOG_UDP_SENDER_ERROR_DELIVERY_FAILED
    );
}

TEST(SolidSyslogUdpSenderDeliveryHealth, StayingDownReportsDeliveryFailedOnlyOnce)
{
    sendNumberFails(0);
    sendNumberFails(1);
    Send();
    Send();
    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogUdpSenderDeliveryHealth, RecoveryAfterDownReportsDeliveryRestored)
{
    sendNumberFails(0);
    Send();
    Send();
    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
    /* The second event, so the count stays explicit rather than pinned at ONCE. */
    CHECK_ERROR_EVENT(
        SOLIDSYSLOG_SEVERITY_NOTICE,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_SENDER_DELIVERY_RESTORED,
        SOLIDSYSLOG_UDP_SENDER_ERROR_DELIVERY_RESTORED
    );
}

/* A discarded record reached nobody, so it is not a recovery: the only report
 * after the failure is the loss. */
TEST(SolidSyslogUdpSenderDeliveryHealth, RecordTooLargeAfterDownDoesNotReportDeliveryRestored)
{
    sendNumberFails(0);
    sendNumberIsTooLarge(1);
    Send();
    Send();
    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
    CHECK_ERROR_EVENT(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_SENDER_RECORDS_LOST,
        SOLIDSYSLOG_UDP_SENDER_ERROR_RECORD_TOO_LARGE
    );
}

TEST(SolidSyslogUdpSenderDeliveryHealth, StayingUpReportsNothing)
{
    Send();
    Send();
    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogUdpSenderDeliveryHealth, NullBufferDoesNotReportDeliveryFailed)
{
    Send(nullptr, TEST_MESSAGE_LEN);
    CHECK_ERROR_EVENT(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogUdpSenderErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_UDP_SENDER_ERROR_SEND_NULL_BUFFER
    );
}
