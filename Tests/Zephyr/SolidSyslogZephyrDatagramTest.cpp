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
#include "SolidSyslogDatagram.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrDatagram.h"
#include "SolidSyslogZephyrDatagramErrors.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogDatagramErrors.h"
#include "SolidSyslogError.h"

// clang-format off
// 6514 rather than 514: 514 is 0x0202, so host and network order are the same
// bytes and an assertion on the port would hold whichever the adapter wrote.
static const char     TEST_PAYLOAD[]    = "<14>1 message";
static const size_t   TEST_PAYLOAD_SIZE = sizeof(TEST_PAYLOAD) - 1U;
static const uint16_t TEST_PORT         = 6514U;
static const uint32_t TEST_IPV4         = 0xC000020AU;
static const uint8_t  TEST_IPV6[16]     = {0x20, 0x01, 0x0D, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x0A};
static const int      TEST_DESCRIPTOR   = 7;
// clang-format on

// clang-format off
#define CHECK_SOCKET_CLOSED_ONCE(descriptor)                           \
    {                                                                  \
        LONGS_EQUAL(1U, ZephyrSocketFake_CloseCallCount());             \
        LONGS_EQUAL((descriptor), ZephyrSocketFake_LastClosedSocket()); \
    }

#define CHECK_ONE_UDP_SOCKET_TAKEN_IN(family)                                \
    {                                                                        \
        LONGS_EQUAL(1U, ZephyrSocketFake_SocketCallCount());                 \
        LONGS_EQUAL((family), ZephyrSocketFake_LastSocketFamily());          \
        LONGS_EQUAL(NET_SOCK_DGRAM, ZephyrSocketFake_LastSocketType());      \
        LONGS_EQUAL(NET_IPPROTO_UDP, ZephyrSocketFake_LastSocketProtocol()); \
    }
// clang-format on

static size_t FakeGetPayloadLimit_ReturnValue;
static void* FakeGetPayloadLimit_LastContext;

static void FakeGetPayloadLimit_Reset()
{
    FakeGetPayloadLimit_ReturnValue = 0U;
    FakeGetPayloadLimit_LastContext = nullptr;
}

static size_t FakeGetPayloadLimit(void* context)
{
    FakeGetPayloadLimit_LastContext = context;
    return FakeGetPayloadLimit_ReturnValue;
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrDatagram)
{
    struct SolidSyslogDatagram* datagram = nullptr;
    struct SolidSyslogAddress*  address  = nullptr;

    void setup() override
    {
        ZephyrSocketFake_Reset();
        datagram = SolidSyslogZephyrDatagram_Create(nullptr);
        address  = SolidSyslogZephyrAddress_Create();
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
        SolidSyslogZephyrDatagram_Destroy(datagram);
    }

    /* Replace the fixture's datagram with one configured to ask the fake
       getter, with the fake's state cleared. */
    void recreateWithGetter(void* context)
    {
        FakeGetPayloadLimit_Reset();
        const struct SolidSyslogZephyrDatagramConfig tuned = {FakeGetPayloadLimit, context};
        SolidSyslogZephyrDatagram_Destroy(datagram);
        datagram = SolidSyslogZephyrDatagram_Create(&tuned);
    }

    [[nodiscard]] enum SolidSyslogDatagramSendResult SendTo() const
    {
        return SolidSyslogDatagram_SendTo(datagram, TEST_PAYLOAD, TEST_PAYLOAD_SIZE, address);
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

    /* Open the datagram and send once, which takes its socket and connects
       it. */
    void openAndSend() const
    {
        CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
        (void) SendTo();
    }

    /* The same, on a stack that then reports this MTU for an IPv4 socket. */
    void connectWhereTheStackReportsAnMtuOf(int mtu) const
    {
        openAndSend();
        ZephyrSocketFake_SetIpMtu(mtu);
    }

    /* The same to an IPv6 destination, on a stack that then reports this MTU
       for an IPv6 socket. */
    void connectOverIpv6WhereTheStackReportsAnMtuOf(int mtu) const
    {
        useAnIpv6Destination();
        openAndSend();
        ZephyrSocketFake_SetIpv6Mtu(mtu);
    }
};

// clang-format on

TEST(SolidSyslogZephyrDatagram, OpenTakesNoSocket)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));

    CALLED_FAKE(ZephyrSocketFake_Socket, NEVER);
}

TEST(SolidSyslogZephyrDatagram, TheFirstSendToAnIpv4DestinationTakesAnIpv4UdpSocket)
{
    openAndSend();

    CHECK_ONE_UDP_SOCKET_TAKEN_IN(NET_AF_INET);
}

TEST(SolidSyslogZephyrDatagram, TheFirstSendToAnIpv6DestinationTakesAnIpv6UdpSocket)
{
    useAnIpv6Destination();

    openAndSend();

    CHECK_ONE_UDP_SOCKET_TAKEN_IN(NET_AF_INET6);
}

TEST(SolidSyslogZephyrDatagram, ASecondSendToTakesNoSecondSocket)
{
    openAndSend();

    (void) SendTo();

    CALLED_FAKE(ZephyrSocketFake_Socket, ONCE);
}

TEST(SolidSyslogZephyrDatagram, ADatagramReopenedTakesItsSocketInTheFamilyOfTheNextDestination)
{
    openAndSend();
    SolidSyslogDatagram_Close(datagram);
    useAnIpv6Destination();

    openAndSend();

    CALLED_FAKE(ZephyrSocketFake_Socket, TWICE);
    LONGS_EQUAL(NET_AF_INET6, ZephyrSocketFake_LastSocketFamily());
}

TEST(SolidSyslogZephyrDatagram, SendToBeforeOpenFailsAndTakesNoSocket)
{
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo());

    CALLED_FAKE(ZephyrSocketFake_Socket, NEVER);
    CALLED_FAKE(ZephyrSocketFake_SendTo, NEVER);
}

TEST(SolidSyslogZephyrDatagram, SendToFailsWhenTheStackWillNotGiveASocket)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetSocketResult(-1);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo());

    CALLED_FAKE(ZephyrSocketFake_SendTo, NEVER);
}

TEST(SolidSyslogZephyrDatagram, ASocketTheStackWouldNotGiveIsAskedForAgainOnTheNextSend)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetSocketResult(-1);
    (void) SendTo();
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo());

    CALLED_FAKE(ZephyrSocketFake_Socket, TWICE);
}

TEST(SolidSyslogZephyrDatagram, SendToAnIpv6DestinationWritesToTheWholeIpv6Address)
{
    useAnIpv6Destination();
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo());

    LONGS_EQUAL(NET_AF_INET6, ZephyrSocketFake_LastSendToIpv6Address()->sin6_family);
    LONGS_EQUAL(net_htons(TEST_PORT), ZephyrSocketFake_LastSendToIpv6Address()->sin6_port);
    MEMCMP_EQUAL(TEST_IPV6, ZephyrSocketFake_LastSendToIpv6Address()->sin6_addr.s6_addr, sizeof(TEST_IPV6));
    LONGS_EQUAL(sizeof(struct net_sockaddr_in6), ZephyrSocketFake_LastSendToAddressLength());
}

TEST(SolidSyslogZephyrDatagram, TheFirstSendToAnIpv6DestinationConnectsToTheWholeIpv6Address)
{
    useAnIpv6Destination();

    openAndSend();

    CALLED_FAKE(ZephyrSocketFake_Connect, ONCE);
    MEMCMP_EQUAL(TEST_IPV6, ZephyrSocketFake_LastConnectIpv6Address()->sin6_addr.s6_addr, sizeof(TEST_IPV6));
    LONGS_EQUAL(sizeof(struct net_sockaddr_in6), ZephyrSocketFake_LastConnectAddressLength());
}

TEST(SolidSyslogZephyrDatagram, SendToWritesThePayloadToTheAddressOnTheSocketItTook)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo());

    LONGS_EQUAL(1U, ZephyrSocketFake_SendToCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastSendToSocket());
    MEMCMP_EQUAL(TEST_PAYLOAD, ZephyrSocketFake_LastSendToPayload(), TEST_PAYLOAD_SIZE);
    LONGS_EQUAL(TEST_PAYLOAD_SIZE, ZephyrSocketFake_LastSendToSize());
    LONGS_EQUAL(net_htons(TEST_PORT), ZephyrSocketFake_LastSendToAddress()->sin_port);
    LONGS_EQUAL(net_htonl(TEST_IPV4), ZephyrSocketFake_LastSendToAddress()->sin_addr.s_addr);
    LONGS_EQUAL(sizeof(struct net_sockaddr_in), ZephyrSocketFake_LastSendToAddressLength());
}

TEST(SolidSyslogZephyrDatagram, SendToAsksTheStackNotToWait)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo());

    LONGS_EQUAL(ZSOCK_MSG_DONTWAIT, ZephyrSocketFake_LastSendToFlags());
}

TEST(SolidSyslogZephyrDatagram, TheFirstSendToConnectsTheSocketToTheDestination)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo());

    CALLED_FAKE(ZephyrSocketFake_Connect, ONCE);
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastConnectSocket());
    LONGS_EQUAL(net_htons(TEST_PORT), ZephyrSocketFake_LastConnectAddress()->sin_port);
    LONGS_EQUAL(net_htonl(TEST_IPV4), ZephyrSocketFake_LastConnectAddress()->sin_addr.s_addr);
    LONGS_EQUAL(sizeof(struct net_sockaddr_in), ZephyrSocketFake_LastConnectAddressLength());
}

TEST(SolidSyslogZephyrDatagram, ASecondSendToDoesNotConnectAgain)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    (void) SendTo();

    (void) SendTo();

    CALLED_FAKE(ZephyrSocketFake_Connect, ONCE);
}

TEST(SolidSyslogZephyrDatagram, SendToConnectsAgainOnceTheDatagramHasBeenClosedAndReopened)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    (void) SendTo();
    SolidSyslogDatagram_Close(datagram);
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));

    (void) SendTo();

    CALLED_FAKE(ZephyrSocketFake_Connect, TWICE);
}

TEST(SolidSyslogZephyrDatagram, ARefusedConnectIsTriedAgainOnTheNextSend)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetConnectResult(-1, ENETUNREACH);
    (void) SendTo();

    (void) SendTo();

    CALLED_FAKE(ZephyrSocketFake_Connect, TWICE);
}

TEST(SolidSyslogZephyrDatagram, SendToStillSendsWhenTheConnectIsRefused)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetConnectResult(-1, ENETUNREACH);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo());

    CALLED_FAKE(ZephyrSocketFake_SendTo, ONCE);
}

TEST(SolidSyslogZephyrDatagram, CloseClosesTheSocketTheDatagramTook)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    openAndSend();

    SolidSyslogDatagram_Close(datagram);

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsZeroUntilConnectedWhenTheIntegratorInstallsNoGetter)
{
    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsWhatTheGetterStates)
{
    recreateWithGetter(nullptr);
    FakeGetPayloadLimit_ReturnValue = 1472U;

    LONGS_EQUAL(1472, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadPassesTheContextToTheGetter)
{
    int context = 0;
    recreateWithGetter(&context);
    FakeGetPayloadLimit_ReturnValue = 1472U;

    (void) SolidSyslogDatagram_MaxPayload(datagram);
    POINTERS_EQUAL(&context, FakeGetPayloadLimit_LastContext);
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadAsksTheGetterOnEveryQuery)
{
    recreateWithGetter(nullptr);
    FakeGetPayloadLimit_ReturnValue = 1472U;
    (void) SolidSyslogDatagram_MaxPayload(datagram);
    FakeGetPayloadLimit_ReturnValue = 1400U;

    LONGS_EQUAL(1400, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsZeroUntilConnectedWhenTheGetterAnswersZero)
{
    recreateWithGetter(nullptr);
    FakeGetPayloadLimit_ReturnValue = 0U;

    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsTheStackMtuLessTheHeadersOnceTheSocketIsConnected)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    connectWhereTheStackReportsAnMtuOf(1500);

    LONGS_EQUAL(1472, SolidSyslogDatagram_MaxPayload(datagram));

    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastGetSockOptSocket());
    LONGS_EQUAL(NET_IPPROTO_IP, ZephyrSocketFake_LastGetSockOptLevel());
    LONGS_EQUAL(ZSOCK_IP_MTU, ZephyrSocketFake_LastGetSockOptName());
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadDoesNotAskTheStackBeforeTheSocketIsConnected)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetIpMtu(1500);

    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));

    CALLED_FAKE(ZephyrSocketFake_GetSockOpt, NEVER);
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsZeroWhereTheStackWouldNotGiveASocket)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetSocketResult(-1);
    (void) SendTo();

    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsZeroWhereAnUnconnectedSendFailsForAReasonOtherThanSize)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetConnectResult(-1, ENETUNREACH);
    ZephyrSocketFake_SetSendToFailure(ENETUNREACH);
    (void) SendTo();

    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsTheTunableWhereAnUnconnectedSendIsRefusedForSize)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetConnectResult(-1, ENETUNREACH);
    ZephyrSocketFake_SetSendToFailure(ENOMEM);
    (void) SendTo();

    LONGS_EQUAL(SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsZeroAgainOnceALaterUnconnectedSendFailsForAnotherReason)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetConnectResult(-1, ENETUNREACH);
    ZephyrSocketFake_SetSendToFailure(ENOMEM);
    (void) SendTo();
    ZephyrSocketFake_SetSendToFailure(ENETUNREACH);
    (void) SendTo();

    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsWhatTheGetterStatesWhateverTheStackAnswers)
{
    recreateWithGetter(nullptr);
    FakeGetPayloadLimit_ReturnValue = 1200U;
    connectWhereTheStackReportsAnMtuOf(1500);

    LONGS_EQUAL(1200, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsTheStackAnswerWhenTheGetterAnswersZero)
{
    recreateWithGetter(nullptr);
    FakeGetPayloadLimit_ReturnValue = 0U;
    connectWhereTheStackReportsAnMtuOf(1500);

    LONGS_EQUAL(1472, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadFallsToTheTunableWhenTheStackRefusesTheOption)
{
    connectWhereTheStackReportsAnMtuOf(1500);
    ZephyrSocketFake_SetGetSockOptFailure(ENOPROTOOPT);

    LONGS_EQUAL(SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadFallsToTheTunableWhenTheStackAnswersANegativeMtu)
{
    connectWhereTheStackReportsAnMtuOf(-1);

    LONGS_EQUAL(SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT, SolidSyslogDatagram_MaxPayload(datagram));
    CALLED_FAKE(ZephyrSocketFake_GetSockOpt, ONCE);
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsZeroAgainOnceTheDatagramIsClosed)
{
    connectWhereTheStackReportsAnMtuOf(1500);
    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsZeroAgainOnceADatagramRefusedForSizeIsClosed)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetConnectResult(-1, ENETUNREACH);
    ZephyrSocketFake_SetSendToFailure(ENOMEM);
    (void) SendTo();
    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadOverIpv6IsTheStackMtuLessTheIpv6Headers)
{
    connectOverIpv6WhereTheStackReportsAnMtuOf(1500);

    LONGS_EQUAL(1452, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadOverIpv6AsksTheStackForTheIpv6Mtu)
{
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    connectOverIpv6WhereTheStackReportsAnMtuOf(1500);

    (void) SolidSyslogDatagram_MaxPayload(datagram);

    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastGetSockOptSocket());
    LONGS_EQUAL(NET_IPPROTO_IPV6, ZephyrSocketFake_LastGetSockOptLevel());
    LONGS_EQUAL(ZSOCK_IPV6_MTU, ZephyrSocketFake_LastGetSockOptName());
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadOverIpv6IsTheSafeSizeWhereTheStackReportsNoMtu)
{
    connectOverIpv6WhereTheStackReportsAnMtuOf(0);

    LONGS_EQUAL(1180, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadOverIpv6IsTheSafeSizeWhereTheStackRefusesTheOption)
{
    connectOverIpv6WhereTheStackReportsAnMtuOf(1500);
    ZephyrSocketFake_SetGetSockOptFailure(ENOPROTOOPT);

    LONGS_EQUAL(1180, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadOverIpv6DoesNotAskTheGetter)
{
    recreateWithGetter(nullptr);
    FakeGetPayloadLimit_ReturnValue = 900U;
    connectOverIpv6WhereTheStackReportsAnMtuOf(1500);

    LONGS_EQUAL(1452, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadOverIpv6IsZeroUntilConnectedWhateverTheGetterStates)
{
    recreateWithGetter(nullptr);
    FakeGetPayloadLimit_ReturnValue = 900U;
    useAnIpv6Destination();
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetSocketResult(-1);
    (void) SendTo();

    LONGS_EQUAL(0, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadOverIpv6IsTheSafeSizeWhereAnUnconnectedSendIsRefusedForSize)
{
    useAnIpv6Destination();
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetConnectResult(-1, ENETUNREACH);
    ZephyrSocketFake_SetSendToFailure(ENOMEM);
    (void) SendTo();

    LONGS_EQUAL(1180, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, MaxPayloadIsTheIpv4AnswerAgainOnceAnIpv6DatagramIsClosed)
{
    recreateWithGetter(nullptr);
    FakeGetPayloadLimit_ReturnValue = 900U;
    connectOverIpv6WhereTheStackReportsAnMtuOf(1500);
    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(900, SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogZephyrDatagram, SendToReportsOversizeWhenTheDatagramIsTooLongForTheStack)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetSendToFailure(EMSGSIZE);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE, SendTo());
}

TEST(SolidSyslogZephyrDatagram, SendToReportsOversizeWhenTheDatagramIsLongerThanTheInterfaceCarries)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetSendToFailure(ENOMEM);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE, SendTo());
}

TEST(SolidSyslogZephyrDatagram, SendToReportsFailureWhenTheStackHasNoBufferForIt)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    ZephyrSocketFake_SetSendToFailure(ENOBUFS);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo());
}

TEST(SolidSyslogZephyrDatagram, CloseWithNothingOpenClosesNoDescriptor)
{
    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(0U, ZephyrSocketFake_CloseCallCount());
}

TEST(SolidSyslogZephyrDatagram, CloseBeforeAnySendClosesNoDescriptor)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));

    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(0U, ZephyrSocketFake_CloseCallCount());
}

TEST(SolidSyslogZephyrDatagram, ADatagramClosedBeforeAnySendCanBeOpenedAgain)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
    SolidSyslogDatagram_Close(datagram);

    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
}

TEST(SolidSyslogZephyrDatagram, ASecondCloseDoesNotCloseTheDescriptorAgain)
{
    openAndSend();
    SolidSyslogDatagram_Close(datagram);

    SolidSyslogDatagram_Close(datagram);

    LONGS_EQUAL(1U, ZephyrSocketFake_CloseCallCount());
}

TEST(SolidSyslogZephyrDatagram, OpeningADatagramThatIsAlreadyOpenIsRefusedAndReported)
{
    SolidSyslogDatagram_Open(datagram);
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(SolidSyslogDatagram_Open(datagram));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
        &SolidSyslogZephyrDatagramErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
    );
}

TEST(SolidSyslogZephyrDatagram, OpeningADatagramThatIsAlreadyOpenLeavesTheSocketItHoldsUntouched)
{
    openAndSend();

    SolidSyslogDatagram_Open(datagram);

    CALLED_FAKE(ZephyrSocketFake_Socket, ONCE);
    CALLED_FAKE(ZephyrSocketFake_Close, NEVER);
}

TEST(SolidSyslogZephyrDatagram, TheErrorSourceNamesItsDetailsThroughDatagramErrors)
{
    CHECK(SolidSyslogDatagramErrors_Name == SolidSyslogZephyrDatagramErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrDatagramPool)
{
    struct SolidSyslogDatagram* pooled[SOLIDSYSLOG_DATAGRAM_POOL_SIZE] = {};
    struct SolidSyslogDatagram* overflow                               = nullptr;
    struct SolidSyslogAddress*  address                                = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrDatagram_Destroy(handle);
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
            slot = SolidSyslogZephyrDatagram_Create(nullptr);
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrDatagramPool, FillingPoolThenOverflowReturnsTheNullDatagram)
{
    FillPool();

    overflow = SolidSyslogZephyrDatagram_Create(nullptr);

    POINTERS_EQUAL(SolidSyslogNullDatagram_Get(), overflow);
}

TEST(SolidSyslogZephyrDatagramPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrDatagram_Create(nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrDatagramErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrDatagramPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrDatagram_Create(nullptr);

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrDatagramPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogZephyrDatagram_Create(nullptr);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogZephyrDatagramPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogZephyrDatagram_Create(nullptr);
    ConfigLockFake_Install();

    SolidSyslogZephyrDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrDatagramPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogZephyrDatagram_Destroy(reinterpret_cast<struct SolidSyslogDatagram*>(&stranger));

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrDatagramPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogZephyrDatagram_Destroy(reinterpret_cast<struct SolidSyslogDatagram*>(&stranger));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrDatagramPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogZephyrDatagram_Create(nullptr);
    SolidSyslogZephyrDatagram_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrDatagramPool, DestroyClosesASocketTheDatagramStillHoldsOpen)
{
    pooled[0] = SolidSyslogZephyrDatagram_Create(nullptr);
    address = SolidSyslogZephyrAddress_Create();
    ZephyrSocketFake_Reset();
    ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
    CHECK_TRUE(SolidSyslogDatagram_Open(pooled[0]));
    (void) SolidSyslogDatagram_SendTo(pooled[0], TEST_PAYLOAD, TEST_PAYLOAD_SIZE, address);

    SolidSyslogZephyrDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
}

TEST(SolidSyslogZephyrDatagramPool, SendingAfterDestroyIsASafeNoOp)
{
    struct SolidSyslogDatagram* stale = SolidSyslogZephyrDatagram_Create(nullptr);
    address = SolidSyslogZephyrAddress_Create();
    SolidSyslogZephyrDatagram_Destroy(stale);
    ZephyrSocketFake_Reset();

    enum SolidSyslogDatagramSendResult sent =
        SolidSyslogDatagram_SendTo(stale, TEST_PAYLOAD, TEST_PAYLOAD_SIZE, address);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, sent);
    LONGS_EQUAL(0U, ZephyrSocketFake_SendToCallCount());
}
