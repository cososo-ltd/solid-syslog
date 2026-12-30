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
#include "SolidSyslogDatagram.h"
#include "SolidSyslogLwipSocketAddress.h"
#include "SolidSyslogLwipSocketAddressPrivate.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipSocketDualStackDatagram.h"
#include "SolidSyslogLwipSocketDualStackDatagramErrors.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogDatagramErrors.h"
#include "SolidSyslogError.h"
#include "SolidSyslogUdpPayload.h"

// clang-format off
// 6514 rather than 514: 514 is 0x0202, so host and network order are the same
// bytes and an assertion on the port would hold whichever the adapter wrote.
static const char     TEST_PAYLOAD[]      = "<14>1 message";
static const size_t   TEST_PAYLOAD_SIZE   = sizeof(TEST_PAYLOAD) - 1U;
static const uint16_t TEST_PORT           = 6514U;
static const uint32_t TEST_IPV4           = 0xC000020AU;
// 2001:db8::1, in the documentation prefix.
static const uint8_t  TEST_IPV6_BYTES[16] = {0x20U, 0x01U, 0x0DU, 0xB8U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0x01U};
static const uint32_t TEST_IPV6_SCOPE     = 3U;
static const int      TEST_DESCRIPTOR     = 7;
static const size_t   TEST_IPV4_LIMIT     = 1400U;
static const size_t   TEST_IPV6_LIMIT     = 1300U;
// clang-format on

// clang-format off
#define CHECK_SOCKET_CLOSED_ONCE(descriptor)                           \
    {                                                                  \
        LONGS_EQUAL(1U, LwipSocketsFake_CloseCallCount());             \
        LONGS_EQUAL((descriptor), LwipSocketsFake_LastClosedSocket()); \
    }

#define CHECK_DATAGRAM_OPENS() CHECK_TRUE(SolidSyslogDatagram_Open(datagram))

#define CHECK_DATAGRAM_OPENS_AND_SENDS()                              \
    {                                                                 \
        CHECK_DATAGRAM_OPENS();                                       \
        LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo()); \
    }
// clang-format on

static int ipv4LimitContext;
static int ipv6LimitContext;
static size_t FakeGetIpv4PayloadLimit_ReturnValue;
static void* FakeGetIpv4PayloadLimit_LastContext;
static size_t FakeGetIpv6PayloadLimit_ReturnValue;
static void* FakeGetIpv6PayloadLimit_LastContext;

static void FakeGetPayloadLimits_Reset()
{
    FakeGetIpv4PayloadLimit_ReturnValue = 0U;
    FakeGetIpv4PayloadLimit_LastContext = nullptr;
    FakeGetIpv6PayloadLimit_ReturnValue = 0U;
    FakeGetIpv6PayloadLimit_LastContext = nullptr;
}

static size_t FakeGetIpv4PayloadLimit(void* context)
{
    FakeGetIpv4PayloadLimit_LastContext = context;
    return FakeGetIpv4PayloadLimit_ReturnValue;
}

static size_t FakeGetIpv6PayloadLimit(void* context)
{
    FakeGetIpv6PayloadLimit_LastContext = context;
    return FakeGetIpv6PayloadLimit_ReturnValue;
}

// clang-format off
TEST_GROUP(SolidSyslogLwipSocketDualStackDatagram)
{
    struct SolidSyslogDatagram* datagram = nullptr;
    struct SolidSyslogAddress*  address  = nullptr;

    void setup() override
    {
        LwipSocketsFake_Reset();
        LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
        datagram = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);
        address  = SolidSyslogLwipSocketAddress_Create();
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
        SolidSyslogLwipSocketDualStackDatagram_Destroy(datagram);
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

    /* Replace the fixture's datagram with one configured to ask the fake
       getters, with the fakes' state cleared. */
    void RecreateWithGetters()
    {
        FakeGetPayloadLimits_Reset();
        const struct SolidSyslogLwipSocketDualStackDatagramConfig tuned = {
            FakeGetIpv4PayloadLimit,
            &ipv4LimitContext,
            FakeGetIpv6PayloadLimit,
            &ipv6LimitContext
        };
        SolidSyslogLwipSocketDualStackDatagram_Destroy(datagram);
        datagram = SolidSyslogLwipSocketDualStackDatagram_Create(&tuned);
    }

    [[nodiscard]] enum SolidSyslogDatagramSendResult SendTo() const
    {
        return SolidSyslogDatagram_SendTo(datagram, TEST_PAYLOAD, TEST_PAYLOAD_SIZE, address);
    }
};

// clang-format on

TEST(SolidSyslogLwipSocketDualStackDatagram, OpenTakesNoSocketBecauseTheFamilyIsNotYetKnown)
{
    CHECK_DATAGRAM_OPENS();

    LONGS_EQUAL(0U, LwipSocketsFake_SocketCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, OpeningADatagramThatIsAlreadyOpenIsRefusedAndReported)
{
    CHECK_DATAGRAM_OPENS();

    CHECK_FALSE(SolidSyslogDatagram_Open(datagram));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
        &SolidSyslogLwipSocketDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
    );
}

TEST(SolidSyslogLwipSocketDualStackDatagram, OpeningADatagramThatIsAlreadyOpenLeavesTheSocketItHoldsUntouched)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    CHECK_FALSE(SolidSyslogDatagram_Open(datagram));

    LONGS_EQUAL(1U, LwipSocketsFake_SocketCallCount());
    LONGS_EQUAL(0U, LwipSocketsFake_CloseCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, ADatagramCanBeOpenedAgainOnceClosed)
{
    CHECK_DATAGRAM_OPENS();
    SolidSyslogDatagram_Close(datagram);

    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToADatagramThatIsNotOpenFails)
{
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToADatagramThatIsNotOpenTakesNoSocket)
{
    (void) SendTo();

    LONGS_EQUAL(0U, LwipSocketsFake_SocketCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, TheSocketForAnIpv4DestinationIsAnIpv4UdpSocket)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(AF_INET, LwipSocketsFake_LastSocketDomain());
    LONGS_EQUAL(SOCK_DGRAM, LwipSocketsFake_LastSocketType());
    LONGS_EQUAL(0, LwipSocketsFake_LastSocketProtocol());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, TheSocketForAnIpv6DestinationIsAnIpv6UdpSocket)
{
    UseAnIpv6Destination();

    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(AF_INET6, LwipSocketsFake_LastSocketDomain());
    LONGS_EQUAL(SOCK_DGRAM, LwipSocketsFake_LastSocketType());
    LONGS_EQUAL(0, LwipSocketsFake_LastSocketProtocol());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, TheSocketIsTakenOnceAcrossSeveralSends)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo());

    LONGS_EQUAL(1U, LwipSocketsFake_SocketCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToFailsWhenNoSocketCanBeTaken)
{
    LwipSocketsFake_SetSocketResult(-1);
    CHECK_DATAGRAM_OPENS();

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo());

    LONGS_EQUAL(0U, LwipSocketsFake_SendToCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, ASendAfterOneThatCouldTakeNoSocketTriesForOneAgain)
{
    LwipSocketsFake_SetSocketResult(-1);
    CHECK_DATAGRAM_OPENS();
    (void) SendTo();
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo());

    LONGS_EQUAL(2U, LwipSocketsFake_SocketCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToWritesThePayloadOnTheSocketItTook)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(1U, LwipSocketsFake_SendToCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, LwipSocketsFake_LastSendToSocket());
    MEMCMP_EQUAL(TEST_PAYLOAD, LwipSocketsFake_LastSendToPayload(), TEST_PAYLOAD_SIZE);
    LONGS_EQUAL(TEST_PAYLOAD_SIZE, LwipSocketsFake_LastSendToSize());
    LONGS_EQUAL(0, LwipSocketsFake_LastSendToFlags());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToAnIpv4DestinationPassesItsAddressAndPort)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(lwip_htons(TEST_PORT), LwipSocketsFake_LastSendToAddress()->sin_port);
    LONGS_EQUAL(lwip_htonl(TEST_IPV4), LwipSocketsFake_LastSendToAddress()->sin_addr.s_addr);
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToAnIpv4DestinationPassesTheLengthOfSockaddrIn)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(sizeof(struct sockaddr_in), LwipSocketsFake_LastSendToAddressLength());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToAnIpv6DestinationPassesItsAddress)
{
    UseAnIpv6Destination();

    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(AF_INET6, LwipSocketsFake_LastSendToAddress6()->sin6_family);
    MEMCMP_EQUAL(TEST_IPV6_BYTES, &LwipSocketsFake_LastSendToAddress6()->sin6_addr, sizeof(TEST_IPV6_BYTES));
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToAnIpv6DestinationPassesItsPort)
{
    UseAnIpv6Destination();

    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(lwip_htons(TEST_PORT), LwipSocketsFake_LastSendToAddress6()->sin6_port);
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToAnIpv6DestinationPassesItsScope)
{
    UseAnIpv6Destination();

    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(TEST_IPV6_SCOPE, LwipSocketsFake_LastSendToAddress6()->sin6_scope_id);
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToAnIpv6DestinationPassesTheLengthOfSockaddrIn6)
{
    UseAnIpv6Destination();

    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(sizeof(struct sockaddr_in6), LwipSocketsFake_LastSendToAddressLength());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToReportsOversizeWhenTheDatagramIsTooLongForTheStack)
{
    CHECK_DATAGRAM_OPENS();
    LwipSocketsFake_SetSendToFailure(EMSGSIZE);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE, SendTo());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToReportsFailureWhenTheStackHasNoBufferForIt)
{
    CHECK_DATAGRAM_OPENS();
    LwipSocketsFake_SetSendToFailure(ENOMEM);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, MaxPayloadBeforeAnySendIsTheIpv4Tunable)
{
    LONGS_EQUAL(SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogLwipSocketDualStackDatagram, MaxPayloadBeforeAnySendIsWhatTheIpv4GetterStates)
{
    RecreateWithGetters();
    FakeGetIpv4PayloadLimit_ReturnValue = TEST_IPV4_LIMIT;

    LONGS_EQUAL(TEST_IPV4_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogLwipSocketDualStackDatagram, MaxPayloadToAnIpv4DestinationIsWhatTheIpv4GetterStates)
{
    RecreateWithGetters();
    FakeGetIpv4PayloadLimit_ReturnValue = TEST_IPV4_LIMIT;
    FakeGetIpv6PayloadLimit_ReturnValue = TEST_IPV6_LIMIT;
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(TEST_IPV4_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogLwipSocketDualStackDatagram, MaxPayloadToAnIpv4DestinationFallsToTheTunableWhenTheGetterAnswersZero)
{
    RecreateWithGetters();
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogLwipSocketDualStackDatagram, MaxPayloadPassesItsContextToTheIpv4Getter)
{
    RecreateWithGetters();

    (void) SolidSyslogDatagram_MaxPayload(datagram);

    POINTERS_EQUAL(&ipv4LimitContext, FakeGetIpv4PayloadLimit_LastContext);
}

TEST(SolidSyslogLwipSocketDualStackDatagram, MaxPayloadToAnIpv6DestinationIsWhatTheIpv6GetterStates)
{
    RecreateWithGetters();
    FakeGetIpv4PayloadLimit_ReturnValue = TEST_IPV4_LIMIT;
    FakeGetIpv6PayloadLimit_ReturnValue = TEST_IPV6_LIMIT;
    UseAnIpv6Destination();
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(TEST_IPV6_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(
    SolidSyslogLwipSocketDualStackDatagram,
    MaxPayloadToAnIpv6DestinationIsTheUnknownPathPayloadWhenNoGetterIsInstalled
)
{
    UseAnIpv6Destination();
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(
    SolidSyslogLwipSocketDualStackDatagram,
    MaxPayloadToAnIpv6DestinationIsTheUnknownPathPayloadWhenTheGetterAnswersZero
)
{
    RecreateWithGetters();
    UseAnIpv6Destination();
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogLwipSocketDualStackDatagram, MaxPayloadPassesItsContextToTheIpv6Getter)
{
    RecreateWithGetters();
    UseAnIpv6Destination();
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    (void) SolidSyslogDatagram_MaxPayload(datagram);

    POINTERS_EQUAL(&ipv6LimitContext, FakeGetIpv6PayloadLimit_LastContext);
}

TEST(SolidSyslogLwipSocketDualStackDatagram, CloseClosesTheSocketItHolds)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    SolidSyslogDatagram_Close(datagram);

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketDualStackDatagram, CloseOfADatagramThatTookNoSocketClosesNothing)
{
    CHECK_DATAGRAM_OPENS();

    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(0U, LwipSocketsFake_CloseCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, ASecondCloseDoesNotCloseTheDescriptorAgain)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();
    SolidSyslogDatagram_Close(datagram);

    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(1U, LwipSocketsFake_CloseCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, SendToFailsOnceClosed)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();
    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, AReopenedDatagramTakesItsSocketInTheFamilyOfItsNewDestination)
{
    CHECK_DATAGRAM_OPENS_AND_SENDS();
    SolidSyslogDatagram_Close(datagram);
    UseAnIpv6Destination();

    CHECK_DATAGRAM_OPENS_AND_SENDS();

    LONGS_EQUAL(AF_INET6, LwipSocketsFake_LastSocketDomain());
}

TEST(SolidSyslogLwipSocketDualStackDatagram, MaxPayloadOfAClosedDatagramIsTheIpv4LimitAgain)
{
    UseAnIpv6Destination();
    CHECK_DATAGRAM_OPENS_AND_SENDS();

    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogLwipSocketDualStackDatagram, TheErrorSourceNamesItsDetailsThroughDatagramErrors)
{
    CHECK(SolidSyslogDatagramErrors_Name == SolidSyslogLwipSocketDualStackDatagramErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogLwipSocketDualStackDatagramPool)
{
    struct SolidSyslogDatagram* pooled[SOLIDSYSLOG_DATAGRAM_POOL_SIZE] = {};
    struct SolidSyslogDatagram* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogLwipSocketDualStackDatagram_Destroy(handle);
            }
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);
        }
    }
};

// clang-format on

TEST(SolidSyslogLwipSocketDualStackDatagramPool, DestroyClosesTheSocketTheDatagramStillHolds)
{
    pooled[0] = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);
    LwipSocketsFake_Reset();
    LwipSocketsFake_SetSocketResult(TEST_DESCRIPTOR);
    struct SolidSyslogAddress* address = SolidSyslogLwipSocketAddress_Create();
    CHECK_TRUE(SolidSyslogDatagram_Open(pooled[0]));
    (void) SolidSyslogDatagram_SendTo(pooled[0], TEST_PAYLOAD, TEST_PAYLOAD_SIZE, address);
    SolidSyslogLwipSocketAddress_Destroy(address);

    SolidSyslogLwipSocketDualStackDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, FillingPoolThenOverflowReturnsTheNullDatagram)
{
    FillPool();

    overflow = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);

    POINTERS_EQUAL(SolidSyslogNullDatagram_Get(), overflow);
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogLwipSocketDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);
    ConfigLockFake_Install();

    SolidSyslogLwipSocketDualStackDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogLwipSocketDualStackDatagram_Destroy((struct SolidSyslogDatagram*) &stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogLwipSocketDualStackDatagram_Destroy((struct SolidSyslogDatagram*) &stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);
    SolidSyslogLwipSocketDualStackDatagram_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogLwipSocketDualStackDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogLwipSocketDualStackDatagramPool, SendingAfterDestroyIsASafeNoOp)
{
    struct SolidSyslogDatagram* stale = SolidSyslogLwipSocketDualStackDatagram_Create(nullptr);
    struct SolidSyslogAddress* address = SolidSyslogLwipSocketAddress_Create();
    SolidSyslogLwipSocketDualStackDatagram_Destroy(stale);
    LwipSocketsFake_Reset();

    enum SolidSyslogDatagramSendResult sent =
        SolidSyslogDatagram_SendTo(stale, TEST_PAYLOAD, TEST_PAYLOAD_SIZE, address);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, sent);
    LONGS_EQUAL(0U, LwipSocketsFake_SendToCallCount());
    SolidSyslogLwipSocketAddress_Destroy(address);
}
