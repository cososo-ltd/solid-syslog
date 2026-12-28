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
#include "SolidSyslogWinsockDualStackDatagram.h"
#include "SolidSyslogWinsockDualStackDatagramErrors.h"
#include "SolidSyslogWinsockDualStackDatagramInternal.h"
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

TEST_GROUP(SolidSyslogWinsockDualStackDatagram)
{
    struct SolidSyslogDatagram* datagram = nullptr;
    struct SolidSyslogAddress* ipv4 = nullptr;
    struct SolidSyslogAddress* ipv6 = nullptr;

    void setup() override
    {
        WinsockFake_Reset();
        UT_PTR_SET(WinsockDualStackDatagram_socket, WinsockFake_socket);
        UT_PTR_SET(WinsockDualStackDatagram_sendto, WinsockFake_sendto);
        UT_PTR_SET(WinsockDualStackDatagram_closesocket, WinsockFake_closesocket);
        UT_PTR_SET(WinsockDualStackDatagram_connect, WinsockFake_connect);
        UT_PTR_SET(WinsockDualStackDatagram_setsockopt, WinsockFake_setsockopt);
        UT_PTR_SET(WinsockDualStackDatagram_getsockopt, WinsockFake_getsockopt);
        datagram = SolidSyslogWinsockDualStackDatagram_Create();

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
        SolidSyslogWinsockDualStackDatagram_Destroy(datagram);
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

TEST(SolidSyslogWinsockDualStackDatagram, CreateDestroyWorksWithoutCrashing)
{
}

TEST(SolidSyslogWinsockDualStackDatagram, OpenReturnsTrue)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
}

TEST(SolidSyslogWinsockDualStackDatagram, OpenTakesNoSocketBecauseTheFamilyIsNotYetKnown)
{
    SolidSyslogDatagram_Open(datagram);
    CALLED_FAKE(WinsockFake_Socket, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagram, OpeningADatagramThatIsAlreadyOpenIsRefusedAndReported)
{
    SolidSyslogDatagram_Open(datagram);
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(SolidSyslogDatagram_Open(datagram));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
        &SolidSyslogWinsockDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
    );
}

TEST(SolidSyslogWinsockDualStackDatagram, OpeningADatagramThatIsAlreadyOpenLeavesTheSocketItHoldsUntouched)
{
    OpenAndSendTo(ipv4);

    SolidSyslogDatagram_Open(datagram);

    CALLED_FAKE(WinsockFake_Socket, ONCE);
    CALLED_FAKE(WinsockFake_Close, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagram, ADatagramCanBeOpenedAgainOnceClosed)
{
    SolidSyslogDatagram_Open(datagram);
    SolidSyslogDatagram_Close(datagram);
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToADatagramThatIsNotOpenFails)
{
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo(ipv4));
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToADatagramThatIsNotOpenTakesNoSocket)
{
    SendTo(ipv4);
    CALLED_FAKE(WinsockFake_Socket, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagram, TheFirstSendTakesADatagramSocket)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(WinsockFake_Socket, ONCE);
    LONGS_EQUAL(SOCK_DGRAM, WinsockFake_SocketType());
}

TEST(SolidSyslogWinsockDualStackDatagram, TheSocketForAnIpv4DestinationIsAnIpv4One)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(AF_INET, WinsockFake_SocketDomain());
}

TEST(SolidSyslogWinsockDualStackDatagram, TheSocketForAnIpv6DestinationIsAnIpv6One)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(AF_INET6, WinsockFake_SocketDomain());
}

TEST(SolidSyslogWinsockDualStackDatagram, TheSocketIsTakenOnceAcrossSeveralSends)
{
    OpenAndSendTo(ipv6);
    SendTo(ipv6);
    CALLED_FAKE(WinsockFake_Socket, ONCE);
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToFailsWhenNoSocketCanBeTaken)
{
    WinsockFake_SetSocketFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv4));
    CALLED_FAKE(WinsockFake_Sendto, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagram, ASendAfterOneThatCouldTakeNoSocketTriesForOneAgain)
{
    WinsockFake_SetSocketFails(true);
    OpenAndSendTo(ipv4);
    WinsockFake_SetSocketFails(false);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo(ipv4));
}

TEST(SolidSyslogWinsockDualStackDatagram, TheFirstSendConnects)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(WinsockFake_Connect, ONCE);
    LONGS_EQUAL(WinsockFake_SocketFd(), WinsockFake_LastConnectFd());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToConnectsOnceAcrossSeveralSends)
{
    OpenAndSendTo(ipv4);
    SendTo(ipv4);
    CALLED_FAKE(WinsockFake_Connect, ONCE);
}

TEST(SolidSyslogWinsockDualStackDatagram, AnIpv4DestinationIsConnectedToAsASockaddrIn)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, WinsockFake_LastConnectAddrAsString());
    LONGS_EQUAL(sizeof(struct sockaddr_in), WinsockFake_LastConnectAddrLen());
}

TEST(SolidSyslogWinsockDualStackDatagram, AnIpv6DestinationIsConnectedToAsASockaddrIn6)
{
    OpenAndSendTo(ipv6);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, WinsockFake_LastConnectAddrAsString());
    LONGS_EQUAL(sizeof(struct sockaddr_in6), WinsockFake_LastConnectAddrLen());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToFailsWhenConnectFails)
{
    WinsockFake_SetConnectFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv4));
    CALLED_FAKE(WinsockFake_Sendto, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagram, ASendAfterAFailedConnectConnectsTheSocketItAlreadyHolds)
{
    WinsockFake_SetConnectFails(true);
    OpenAndSendTo(ipv4);
    WinsockFake_SetConnectFails(false);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo(ipv4));

    CALLED_FAKE(WinsockFake_Socket, ONCE);
}

TEST(SolidSyslogWinsockDualStackDatagram, AnIpv4SocketHasIpv4PathMtuDiscoveryTurnedOn)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(IP_PMTUDISC_DO, WinsockFake_LastSetSockOptValue(IPPROTO_IP, IP_MTU_DISCOVER));
    CHECK_FALSE(WinsockFake_HasSetSockOpt(IPPROTO_IPV6, IPV6_MTU_DISCOVER));
}

TEST(SolidSyslogWinsockDualStackDatagram, AnIpv6SocketHasIpv6PathMtuDiscoveryTurnedOn)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(IP_PMTUDISC_DO, WinsockFake_LastSetSockOptValue(IPPROTO_IPV6, IPV6_MTU_DISCOVER));
    CHECK_FALSE(WinsockFake_HasSetSockOpt(IPPROTO_IP, IP_MTU_DISCOVER));
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToCallsSendtoOnce)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(WinsockFake_Sendto, ONCE);
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToPassesBuffer)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_MESSAGE, WinsockFake_LastBufAsString());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToPassesLength)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(TEST_MESSAGE_LEN, WinsockFake_LastLen());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToPassesFlagsZero)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(0, WinsockFake_LastFlags());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToPassesSocketFd)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(WinsockFake_SocketFd(), WinsockFake_LastSendtoFd());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToAnIpv4DestinationPassesItsHost)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, WinsockFake_LastAddrAsString());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToAnIpv4DestinationPassesItsPort)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(TEST_PORT, WinsockFake_LastPort());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToAnIpv4DestinationPassesAddrlenOfSockaddrIn)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(sizeof(struct sockaddr_in), WinsockFake_LastAddrLen());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToAnIpv6DestinationPassesItsHost)
{
    OpenAndSendTo(ipv6);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, WinsockFake_LastAddrAsString());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToAnIpv6DestinationPassesItsPort)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(TEST_PORT, WinsockFake_LastPort());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToAnIpv6DestinationPassesItsScope)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(TEST_IPV6_SCOPE, WinsockFake_LastAddrScopeId());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToAnIpv6DestinationPassesAddrlenOfSockaddrIn6)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(sizeof(struct sockaddr_in6), WinsockFake_LastAddrLen());
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToReturnsSentOnSuccess)
{
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToReturnsFailedOnSendtoFailure)
{
    WinsockFake_SetSendtoFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToReturnsOversizeOnWsaemsgsize)
{
    WinsockFake_FailNextSendtoWithLastError(WSAEMSGSIZE);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadBeforeAnySendIsTheSmallerUnknownPathPayload)
{
    SolidSyslogDatagram_Open(datagram);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
    CALLED_FAKE(WinsockFake_GetSockOpt, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadOfAConnectedIpv4SocketComesFromItsPathMtu)
{
    OpenAndSendTo(ipv4);
    WinsockFake_SetIpMtu(TEST_MTU);
    LONGS_EQUAL(SolidSyslogUdpPayload_FromMtu(TEST_MTU, false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadOfAConnectedIpv4SocketAsksForTheIpv4PathMtu)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_MaxPayload(datagram);
    CALLED_FAKE(WinsockFake_GetSockOpt, ONCE);
    LONGS_EQUAL(IPPROTO_IP, WinsockFake_LastGetSockOptLevel());
    LONGS_EQUAL(IP_MTU, WinsockFake_LastGetSockOptOptname());
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadOfAConnectedIpv6SocketComesFromItsPathMtu)
{
    OpenAndSendTo(ipv6);
    WinsockFake_SetIpv6Mtu(TEST_MTU);
    LONGS_EQUAL(SolidSyslogUdpPayload_FromMtu(TEST_MTU, true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadOfAConnectedIpv6SocketAsksForTheIpv6PathMtu)
{
    OpenAndSendTo(ipv6);
    SolidSyslogDatagram_MaxPayload(datagram);
    CALLED_FAKE(WinsockFake_GetSockOpt, ONCE);
    LONGS_EQUAL(IPPROTO_IPV6, WinsockFake_LastGetSockOptLevel());
    LONGS_EQUAL(IPV6_MTU, WinsockFake_LastGetSockOptOptname());
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadFallsBackToTheIpv4UnknownPathPayloadWhenItsLookupFails)
{
    OpenAndSendTo(ipv4);
    WinsockFake_SetIpMtuLookupFails(true);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadFallsBackToTheIpv6UnknownPathPayloadWhenItsLookupFails)
{
    OpenAndSendTo(ipv6);
    WinsockFake_SetIpv6MtuLookupFails(true);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadFallsBackWhenThePathMtuIsNotPositive)
{
    OpenAndSendTo(ipv6);
    WinsockFake_SetIpv6Mtu(0);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadOfAnIpv6SocketThatCouldNotConnectIsTheIpv6UnknownPathPayload)
{
    WinsockFake_SetConnectFails(true);
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
    CALLED_FAKE(WinsockFake_GetSockOpt, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagram, CloseClosesTheSocketItHolds)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);
    CALLED_FAKE(WinsockFake_Close, ONCE);
    LONGS_EQUAL(WinsockFake_SocketFd(), WinsockFake_LastClosedFd());
}

TEST(SolidSyslogWinsockDualStackDatagram, CloseOfADatagramThatTookNoSocketClosesNothing)
{
    SolidSyslogDatagram_Open(datagram);
    SolidSyslogDatagram_Close(datagram);
    CALLED_FAKE(WinsockFake_Close, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagram, SendToFailsOnceClosed)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo(ipv4));
}

TEST(SolidSyslogWinsockDualStackDatagram, AReopenedDatagramTakesItsSocketInTheFamilyOfItsNewDestination)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);

    OpenAndSendTo(ipv6);

    LONGS_EQUAL(2, WinsockFake_SocketCallCount());
    LONGS_EQUAL(AF_INET6, WinsockFake_SocketDomain());
}

TEST(SolidSyslogWinsockDualStackDatagram, AReopenedDatagramConnectsAgain)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);

    OpenAndSendTo(ipv6);

    LONGS_EQUAL(2, WinsockFake_ConnectCallCount());
}

TEST(SolidSyslogWinsockDualStackDatagram, MaxPayloadOfAClosedDatagramIsTheSmallerUnknownPathPayloadAgain)
{
    OpenAndSendTo(ipv6);
    SolidSyslogDatagram_Close(datagram);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogWinsockDualStackDatagram, DestroyClosesTheSocketItHolds)
{
    OpenAndSendTo(ipv4);

    SolidSyslogWinsockDualStackDatagram_Destroy(datagram);
    datagram = SolidSyslogWinsockDualStackDatagram_Create();

    CALLED_FAKE(WinsockFake_Close, ONCE);
}

TEST(SolidSyslogWinsockDualStackDatagram, TheErrorSourceNamesItsDetailsThroughDatagramErrors)
{
    CHECK(SolidSyslogDatagramErrors_Name == SolidSyslogWinsockDualStackDatagramErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogWinsockDualStackDatagramPool)
{
    struct SolidSyslogDatagram* pooled[SOLIDSYSLOG_DATAGRAM_POOL_SIZE] = {};
    struct SolidSyslogDatagram* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogWinsockDualStackDatagram_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogWinsockDualStackDatagram_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogWinsockDualStackDatagram_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogWinsockDualStackDatagramPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogWinsockDualStackDatagram_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogWinsockDualStackDatagramPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogWinsockDualStackDatagram_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogWinsockDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogWinsockDualStackDatagramPool, FallbackSendToReturnsSent)
{
    FillPool();
    overflow = SolidSyslogWinsockDualStackDatagram_Create();

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SolidSyslogDatagram_SendTo(overflow, "x", 1, nullptr));
}

TEST(SolidSyslogWinsockDualStackDatagramPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogWinsockDualStackDatagram_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockDualStackDatagramPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogWinsockDualStackDatagram_Create();

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogWinsockDualStackDatagramPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogWinsockDualStackDatagram_Create();
    ConfigLockFake_Install();

    SolidSyslogWinsockDualStackDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockDualStackDatagramPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogDatagram stranger = {};

    SolidSyslogWinsockDualStackDatagram_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogWinsockDualStackDatagramPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogDatagram stranger = {};

    SolidSyslogWinsockDualStackDatagram_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogWinsockDualStackDatagramPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogWinsockDualStackDatagram_Create();
    SolidSyslogWinsockDualStackDatagram_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogWinsockDualStackDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}
