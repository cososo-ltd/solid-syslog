#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;
#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogDatagram.h"
#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogUdpPayload.h"
#include "SolidSyslogWinsockAddress.h"
#include "SolidSyslogWinsockAddressPrivate.h"
#include "SolidSyslogWinsockDatagram.h"
#include "SolidSyslogWinsockDatagramErrors.h"
#include "SolidSyslogWinsockDatagramInternal.h"
#include "SolidSyslogDatagramErrors.h"
#include "SolidSyslogError.h"
#include "WinsockFake.h"
#include <cstdint>
#include <winsock2.h>
#include <ws2tcpip.h>

// clang-format off
static const char* const TEST_MESSAGE      = "hello";
static const size_t      TEST_MESSAGE_LEN  = 5;
static const char* const TEST_IPV4_ADDRESS = "127.0.0.1";
static const char* const TEST_IPV6_ADDRESS = "2001:db8::1";
static const unsigned    TEST_IPV6_SCOPE   = 3U;
static const int         TEST_PORT         = 514;
static const int         TEST_MTU          = 1500;

TEST_GROUP(SolidSyslogWinsockDatagram)
{
    struct SolidSyslogDatagram* datagram = nullptr;
    struct SolidSyslogAddress* ipv4 = nullptr;
    struct SolidSyslogAddress* ipv6 = nullptr;

    void setup() override
    {
        WinsockFake_Reset();
        UT_PTR_SET(Winsock_socket, WinsockFake_socket);
        UT_PTR_SET(Winsock_sendto, WinsockFake_sendto);
        UT_PTR_SET(Winsock_closesocket, WinsockFake_closesocket);
        UT_PTR_SET(Winsock_connect, WinsockFake_connect);
        UT_PTR_SET(Winsock_setsockopt, WinsockFake_setsockopt);
        UT_PTR_SET(Winsock_getsockopt, WinsockFake_getsockopt);
        datagram = SolidSyslogWinsockDatagram_Create();

        ipv4                   = SolidSyslogWinsockAddress_Create();
        struct sockaddr_in sin = {};
        sin.sin_family         = AF_INET;
        sin.sin_port           = htons(TEST_PORT);
        inet_pton(AF_INET, TEST_IPV4_ADDRESS, &sin.sin_addr);
        SolidSyslogWinsockAddress_SetSockaddrIn(ipv4, &sin);

        ipv6                      = SolidSyslogWinsockAddress_Create();
        struct sockaddr_in6* sin6 = SolidSyslogWinsockAddress_AsSockaddrIn6(ipv6);
        sin6->sin6_family         = AF_INET6;
        sin6->sin6_port           = htons(TEST_PORT);
        sin6->sin6_scope_id       = TEST_IPV6_SCOPE;
        inet_pton(AF_INET6, TEST_IPV6_ADDRESS, &sin6->sin6_addr);
    }

    void teardown() override
    {
        SolidSyslogWinsockAddress_Destroy(ipv6);
        SolidSyslogWinsockAddress_Destroy(ipv4);
        SolidSyslogWinsockDatagram_Destroy(datagram);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- most tests send for the effect, not the result
    enum SolidSyslogDatagramSendResult SendTo(const struct SolidSyslogAddress* addr) const
    {
        return SolidSyslogDatagram_SendTo(datagram, TEST_MESSAGE, TEST_MESSAGE_LEN, addr);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- most tests send for the effect, not the result
    enum SolidSyslogDatagramSendResult OpenAndSendTo(const struct SolidSyslogAddress* addr) const
    {
        SolidSyslogDatagram_Open(datagram);
        return SendTo(addr);
    }
};

// clang-format on

TEST(SolidSyslogWinsockDatagram, CreateDestroyWorksWithoutCrashing)
{
}

TEST(SolidSyslogWinsockDatagram, OpenReturnsTrue)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
}

TEST(SolidSyslogWinsockDatagram, OpenTakesNoSocketBecauseTheFamilyIsNotYetKnown)
{
    SolidSyslogDatagram_Open(datagram);
    CALLED_FAKE(WinsockFake_Socket, NEVER);
}

TEST(SolidSyslogWinsockDatagram, OpeningADatagramThatIsAlreadyOpenIsRefusedAndReported)
{
    SolidSyslogDatagram_Open(datagram);
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(SolidSyslogDatagram_Open(datagram));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
        &SolidSyslogWinsockDatagramErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
    );
}

TEST(SolidSyslogWinsockDatagram, OpeningADatagramThatIsAlreadyOpenLeavesTheSocketItHoldsUntouched)
{
    OpenAndSendTo(ipv4);

    SolidSyslogDatagram_Open(datagram);

    CALLED_FAKE(WinsockFake_Socket, ONCE);
    CALLED_FAKE(WinsockFake_Close, NEVER);
}

TEST(SolidSyslogWinsockDatagram, ADatagramCanBeOpenedAgainOnceClosed)
{
    SolidSyslogDatagram_Open(datagram);
    SolidSyslogDatagram_Close(datagram);
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
}

TEST(SolidSyslogWinsockDatagram, SendToADatagramThatIsNotOpenFails)
{
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo(ipv4));
}

TEST(SolidSyslogWinsockDatagram, SendToADatagramThatIsNotOpenTakesNoSocket)
{
    SendTo(ipv4);
    CALLED_FAKE(WinsockFake_Socket, NEVER);
}

TEST(SolidSyslogWinsockDatagram, TheFirstSendTakesADatagramSocket)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(WinsockFake_Socket, ONCE);
    LONGS_EQUAL(SOCK_DGRAM, WinsockFake_SocketType());
}

TEST(SolidSyslogWinsockDatagram, TheSocketForAnIpv4DestinationIsAnIpv4One)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(AF_INET, WinsockFake_SocketDomain());
}

TEST(SolidSyslogWinsockDatagram, TheSocketForAnIpv6DestinationIsAnIpv6One)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(AF_INET6, WinsockFake_SocketDomain());
}

TEST(SolidSyslogWinsockDatagram, TheSocketIsTakenOnceAcrossSeveralSends)
{
    OpenAndSendTo(ipv6);
    SendTo(ipv6);
    CALLED_FAKE(WinsockFake_Socket, ONCE);
}

TEST(SolidSyslogWinsockDatagram, SendToFailsWhenNoSocketCanBeTaken)
{
    WinsockFake_SetSocketFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv4));
    CALLED_FAKE(WinsockFake_Sendto, NEVER);
}

TEST(SolidSyslogWinsockDatagram, ASendAfterOneThatCouldTakeNoSocketTriesForOneAgain)
{
    WinsockFake_SetSocketFails(true);
    OpenAndSendTo(ipv4);
    WinsockFake_SetSocketFails(false);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo(ipv4));
}

TEST(SolidSyslogWinsockDatagram, TheFirstSendConnects)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(WinsockFake_Connect, ONCE);
    LONGS_EQUAL(WinsockFake_SocketFd(), WinsockFake_LastConnectFd());
}

TEST(SolidSyslogWinsockDatagram, SendToConnectsOnceAcrossSeveralSends)
{
    OpenAndSendTo(ipv4);
    SendTo(ipv4);
    CALLED_FAKE(WinsockFake_Connect, ONCE);
}

TEST(SolidSyslogWinsockDatagram, AnIpv4DestinationIsConnectedToAsASockaddrIn)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, WinsockFake_LastConnectAddrAsString());
    LONGS_EQUAL(sizeof(struct sockaddr_in), WinsockFake_LastConnectAddrLen());
}

TEST(SolidSyslogWinsockDatagram, AnIpv6DestinationIsConnectedToAsASockaddrIn6)
{
    OpenAndSendTo(ipv6);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, WinsockFake_LastConnectAddrAsString());
    LONGS_EQUAL(sizeof(struct sockaddr_in6), WinsockFake_LastConnectAddrLen());
}

TEST(SolidSyslogWinsockDatagram, SendToFailsWhenConnectFails)
{
    WinsockFake_SetConnectFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv4));
    CALLED_FAKE(WinsockFake_Sendto, NEVER);
}

TEST(SolidSyslogWinsockDatagram, ASendAfterAFailedConnectConnectsTheSocketItAlreadyHolds)
{
    WinsockFake_SetConnectFails(true);
    OpenAndSendTo(ipv4);
    WinsockFake_SetConnectFails(false);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo(ipv4));

    CALLED_FAKE(WinsockFake_Socket, ONCE);
}

TEST(SolidSyslogWinsockDatagram, AnIpv4SocketHasIpv4PathMtuDiscoveryTurnedOn)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(IP_PMTUDISC_DO, WinsockFake_LastSetSockOptValue(IPPROTO_IP, IP_MTU_DISCOVER));
    CHECK_FALSE(WinsockFake_HasSetSockOpt(IPPROTO_IPV6, IPV6_MTU_DISCOVER));
}

TEST(SolidSyslogWinsockDatagram, AnIpv6SocketHasIpv6PathMtuDiscoveryTurnedOn)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(IP_PMTUDISC_DO, WinsockFake_LastSetSockOptValue(IPPROTO_IPV6, IPV6_MTU_DISCOVER));
    CHECK_FALSE(WinsockFake_HasSetSockOpt(IPPROTO_IP, IP_MTU_DISCOVER));
}

TEST(SolidSyslogWinsockDatagram, SendToCallsSendtoOnce)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(WinsockFake_Sendto, ONCE);
}

TEST(SolidSyslogWinsockDatagram, SendToPassesBuffer)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_MESSAGE, WinsockFake_LastBufAsString());
}

TEST(SolidSyslogWinsockDatagram, SendToPassesLength)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(TEST_MESSAGE_LEN, WinsockFake_LastLen());
}

TEST(SolidSyslogWinsockDatagram, SendToPassesFlagsZero)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(0, WinsockFake_LastFlags());
}

TEST(SolidSyslogWinsockDatagram, SendToPassesSocketFd)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(WinsockFake_SocketFd(), WinsockFake_LastSendtoFd());
}

TEST(SolidSyslogWinsockDatagram, SendToAnIpv4DestinationPassesItsHost)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, WinsockFake_LastAddrAsString());
}

TEST(SolidSyslogWinsockDatagram, SendToAnIpv4DestinationPassesItsPort)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(TEST_PORT, WinsockFake_LastPort());
}

TEST(SolidSyslogWinsockDatagram, SendToAnIpv4DestinationPassesAddrlenOfSockaddrIn)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(sizeof(struct sockaddr_in), WinsockFake_LastAddrLen());
}

TEST(SolidSyslogWinsockDatagram, SendToAnIpv6DestinationPassesItsHost)
{
    OpenAndSendTo(ipv6);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, WinsockFake_LastAddrAsString());
}

TEST(SolidSyslogWinsockDatagram, SendToAnIpv6DestinationPassesItsPort)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(TEST_PORT, WinsockFake_LastPort());
}

TEST(SolidSyslogWinsockDatagram, SendToAnIpv6DestinationPassesItsScope)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(TEST_IPV6_SCOPE, WinsockFake_LastAddrScopeId());
}

TEST(SolidSyslogWinsockDatagram, SendToAnIpv6DestinationPassesAddrlenOfSockaddrIn6)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(sizeof(struct sockaddr_in6), WinsockFake_LastAddrLen());
}

TEST(SolidSyslogWinsockDatagram, SendToReturnsSentOnSuccess)
{
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogWinsockDatagram, SendToReturnsFailedOnSendtoFailure)
{
    WinsockFake_SetSendtoFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogWinsockDatagram, SendToReturnsOversizeOnWsaemsgsize)
{
    WinsockFake_FailNextSendtoWithLastError(WSAEMSGSIZE);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadBeforeAnySendIsTheSmallerUnknownPathPayload)
{
    SolidSyslogDatagram_Open(datagram);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
    CALLED_FAKE(WinsockFake_GetSockOpt, NEVER);
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadOfAConnectedIpv4SocketComesFromItsPathMtu)
{
    OpenAndSendTo(ipv4);
    WinsockFake_SetIpMtu(TEST_MTU);
    LONGS_EQUAL(SolidSyslogUdpPayload_FromMtu(TEST_MTU, false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadOfAConnectedIpv4SocketAsksForTheIpv4PathMtu)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_MaxPayload(datagram);
    CALLED_FAKE(WinsockFake_GetSockOpt, ONCE);
    LONGS_EQUAL(IPPROTO_IP, WinsockFake_LastGetSockOptLevel());
    LONGS_EQUAL(IP_MTU, WinsockFake_LastGetSockOptOptname());
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadOfAConnectedIpv6SocketComesFromItsPathMtu)
{
    OpenAndSendTo(ipv6);
    WinsockFake_SetIpv6Mtu(TEST_MTU);
    LONGS_EQUAL(SolidSyslogUdpPayload_FromMtu(TEST_MTU, true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadOfAConnectedIpv6SocketAsksForTheIpv6PathMtu)
{
    OpenAndSendTo(ipv6);
    SolidSyslogDatagram_MaxPayload(datagram);
    CALLED_FAKE(WinsockFake_GetSockOpt, ONCE);
    LONGS_EQUAL(IPPROTO_IPV6, WinsockFake_LastGetSockOptLevel());
    LONGS_EQUAL(IPV6_MTU, WinsockFake_LastGetSockOptOptname());
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadFallsBackToTheIpv4UnknownPathPayloadWhenItsLookupFails)
{
    OpenAndSendTo(ipv4);
    WinsockFake_SetIpMtuLookupFails(true);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadFallsBackToTheIpv6UnknownPathPayloadWhenItsLookupFails)
{
    OpenAndSendTo(ipv6);
    WinsockFake_SetIpv6MtuLookupFails(true);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadFallsBackWhenThePathMtuIsNotPositive)
{
    OpenAndSendTo(ipv6);
    WinsockFake_SetIpv6Mtu(0);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadOfAnIpv6SocketThatCouldNotConnectIsTheIpv6UnknownPathPayload)
{
    WinsockFake_SetConnectFails(true);
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
    CALLED_FAKE(WinsockFake_GetSockOpt, NEVER);
}

TEST(SolidSyslogWinsockDatagram, CloseClosesTheSocketItHolds)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);
    CALLED_FAKE(WinsockFake_Close, ONCE);
    LONGS_EQUAL(WinsockFake_SocketFd(), WinsockFake_LastClosedFd());
}

TEST(SolidSyslogWinsockDatagram, CloseOfADatagramThatTookNoSocketClosesNothing)
{
    SolidSyslogDatagram_Open(datagram);
    SolidSyslogDatagram_Close(datagram);
    CALLED_FAKE(WinsockFake_Close, NEVER);
}

TEST(SolidSyslogWinsockDatagram, SendToFailsOnceClosed)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo(ipv4));
}

TEST(SolidSyslogWinsockDatagram, AReopenedDatagramTakesItsSocketInTheFamilyOfItsNewDestination)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);

    OpenAndSendTo(ipv6);

    LONGS_EQUAL(2, WinsockFake_SocketCallCount());
    LONGS_EQUAL(AF_INET6, WinsockFake_SocketDomain());
}

TEST(SolidSyslogWinsockDatagram, AReopenedDatagramConnectsAgain)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);

    OpenAndSendTo(ipv6);

    LONGS_EQUAL(2, WinsockFake_ConnectCallCount());
}

TEST(SolidSyslogWinsockDatagram, MaxPayloadOfAClosedDatagramIsTheSmallerUnknownPathPayloadAgain)
{
    OpenAndSendTo(ipv6);
    SolidSyslogDatagram_Close(datagram);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDatagram, DestroyClosesTheSocketItHolds)
{
    OpenAndSendTo(ipv4);

    SolidSyslogWinsockDatagram_Destroy(datagram);
    datagram = SolidSyslogWinsockDatagram_Create();

    CALLED_FAKE(WinsockFake_Close, ONCE);
}

TEST(SolidSyslogWinsockDatagram, TheErrorSourceNamesItsDetailsThroughDatagramErrors)
{
    CHECK(SolidSyslogDatagramErrors_Name == SolidSyslogWinsockDatagramErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogWinsockDatagramPool)
{
    struct SolidSyslogDatagram* pooled[SOLIDSYSLOG_DATAGRAM_POOL_SIZE] = {};
    struct SolidSyslogDatagram* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogWinsockDatagram_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogWinsockDatagram_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogWinsockDatagram_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogWinsockDatagramPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogWinsockDatagram_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogWinsockDatagramPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogWinsockDatagram_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogWinsockDatagramErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogWinsockDatagramPool, FallbackSendToReturnsSent)
{
    FillPool();
    overflow = SolidSyslogWinsockDatagram_Create();

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SolidSyslogDatagram_SendTo(overflow, "x", 1, nullptr));
}

TEST(SolidSyslogWinsockDatagramPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogWinsockDatagram_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockDatagramPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogWinsockDatagram_Create();

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogWinsockDatagramPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogWinsockDatagram_Create();
    ConfigLockFake_Install();

    SolidSyslogWinsockDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockDatagramPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogDatagram stranger = {};

    SolidSyslogWinsockDatagram_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogWinsockDatagramPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogDatagram stranger = {};

    SolidSyslogWinsockDatagram_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogWinsockDatagramPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogWinsockDatagram_Create();
    SolidSyslogWinsockDatagram_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogWinsockDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}
