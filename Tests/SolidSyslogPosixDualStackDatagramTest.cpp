#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;
#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SocketFake.h"
#include "SolidSyslogDatagram.h"
#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPosixAddress.h"
#include "SolidSyslogPosixAddressPrivate.h"
#include "SolidSyslogPosixDualStackDatagram.h"
#include "SolidSyslogPosixDualStackDatagramErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogUdpPayload.h"
#include "SolidSyslogDatagramErrors.h"
#include "SolidSyslogError.h"
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>

// clang-format off
static const char* const TEST_MESSAGE      = "hello";
static const size_t      TEST_MESSAGE_LEN  = 5;
static const char* const TEST_IPV4_ADDRESS = "127.0.0.1";
static const char* const TEST_IPV6_ADDRESS = "2001:db8::1";
static const unsigned    TEST_IPV6_SCOPE   = 3U;
static const int         TEST_PORT         = 514;
static const int         TEST_MTU          = 1500;

TEST_GROUP(SolidSyslogPosixDualStackDatagram)
{
    struct SolidSyslogDatagram* datagram = nullptr;
    struct SolidSyslogAddress* ipv4 = nullptr;
    struct SolidSyslogAddress* ipv6 = nullptr;

    void setup() override
    {
        SocketFake_Reset();
        datagram = SolidSyslogPosixDualStackDatagram_Create();

        ipv4                   = SolidSyslogPosixAddress_Create();
        struct sockaddr_in sin = {};
        sin.sin_family         = AF_INET;
        sin.sin_port           = htons(TEST_PORT);
        inet_pton(AF_INET, TEST_IPV4_ADDRESS, &sin.sin_addr);
        SolidSyslogPosixAddress_SetSockaddrIn(ipv4, &sin);

        ipv6                      = SolidSyslogPosixAddress_Create();
        struct sockaddr_in6* sin6 = SolidSyslogPosixAddress_AsSockaddrIn6(ipv6);
        sin6->sin6_family         = AF_INET6;
        sin6->sin6_port           = htons(TEST_PORT);
        sin6->sin6_scope_id       = TEST_IPV6_SCOPE;
        inet_pton(AF_INET6, TEST_IPV6_ADDRESS, &sin6->sin6_addr);
    }

    void teardown() override
    {
        SolidSyslogPosixAddress_Destroy(ipv6);
        SolidSyslogPosixAddress_Destroy(ipv4);
        SolidSyslogPosixDualStackDatagram_Destroy(datagram);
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

TEST(SolidSyslogPosixDualStackDatagram, CreateDestroyWorksWithoutCrashing)
{
}

TEST(SolidSyslogPosixDualStackDatagram, OpenReturnsTrue)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
}

TEST(SolidSyslogPosixDualStackDatagram, OpenTakesNoSocketBecauseTheFamilyIsNotYetKnown)
{
    SolidSyslogDatagram_Open(datagram);
    CALLED_FAKE(SocketFake_Socket, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagram, OpeningADatagramThatIsAlreadyOpenIsRefusedAndReported)
{
    SolidSyslogDatagram_Open(datagram);
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(SolidSyslogDatagram_Open(datagram));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
        &SolidSyslogPosixDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
    );
}

TEST(SolidSyslogPosixDualStackDatagram, OpeningADatagramThatIsAlreadyOpenLeavesTheSocketItHoldsUntouched)
{
    OpenAndSendTo(ipv4);

    SolidSyslogDatagram_Open(datagram);

    CALLED_FAKE(SocketFake_Socket, ONCE);
    CALLED_FAKE(SocketFake_Close, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagram, ADatagramCanBeOpenedAgainOnceClosed)
{
    SolidSyslogDatagram_Open(datagram);
    SolidSyslogDatagram_Close(datagram);
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));
}

TEST(SolidSyslogPosixDualStackDatagram, SendToADatagramThatIsNotOpenFails)
{
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo(ipv4));
}

TEST(SolidSyslogPosixDualStackDatagram, SendToADatagramThatIsNotOpenTakesNoSocket)
{
    SendTo(ipv4);
    CALLED_FAKE(SocketFake_Socket, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagram, TheFirstSendTakesADatagramSocket)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(SocketFake_Socket, ONCE);
    LONGS_EQUAL(SOCK_DGRAM, SocketFake_SocketType());
}

TEST(SolidSyslogPosixDualStackDatagram, TheSocketForAnIpv4DestinationIsAnIpv4One)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(AF_INET, SocketFake_SocketDomain());
}

TEST(SolidSyslogPosixDualStackDatagram, TheSocketForAnIpv6DestinationIsAnIpv6One)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(AF_INET6, SocketFake_SocketDomain());
}

TEST(SolidSyslogPosixDualStackDatagram, TheSocketIsTakenOnceAcrossSeveralSends)
{
    OpenAndSendTo(ipv6);
    SendTo(ipv6);
    CALLED_FAKE(SocketFake_Socket, ONCE);
}

TEST(SolidSyslogPosixDualStackDatagram, SendToFailsWhenNoSocketCanBeTaken)
{
    SocketFake_SetSocketFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv4));
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagram, ASendAfterOneThatCouldTakeNoSocketTriesForOneAgain)
{
    SocketFake_SetSocketFails(true);
    OpenAndSendTo(ipv4);
    SocketFake_SetSocketFails(false);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo(ipv4));
}

TEST(SolidSyslogPosixDualStackDatagram, TheFirstSendConnects)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(SocketFake_Connect, ONCE);
    LONGS_EQUAL(SocketFake_SocketFd(), SocketFake_LastConnectFd());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToConnectsOnceAcrossSeveralSends)
{
    OpenAndSendTo(ipv4);
    SendTo(ipv4);
    CALLED_FAKE(SocketFake_Connect, ONCE);
}

TEST(SolidSyslogPosixDualStackDatagram, AnIpv4DestinationIsConnectedToAsASockaddrIn)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, SocketFake_LastConnectAddrAsString());
    LONGS_EQUAL(sizeof(struct sockaddr_in), SocketFake_LastConnectAddrLen());
}

TEST(SolidSyslogPosixDualStackDatagram, AnIpv6DestinationIsConnectedToAsASockaddrIn6)
{
    OpenAndSendTo(ipv6);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, SocketFake_LastConnectAddrAsString());
    LONGS_EQUAL(sizeof(struct sockaddr_in6), SocketFake_LastConnectAddrLen());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToFailsWhenConnectFails)
{
    SocketFake_SetConnectFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv4));
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagram, ASendAfterAFailedConnectConnectsTheSocketItAlreadyHolds)
{
    SocketFake_SetConnectFails(true);
    OpenAndSendTo(ipv4);
    SocketFake_SetConnectFails(false);

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SendTo(ipv4));

    CALLED_FAKE(SocketFake_Socket, ONCE);
}

TEST(SolidSyslogPosixDualStackDatagram, AnIpv4SocketHasIpv4PathMtuDiscoveryTurnedOn)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(IP_PMTUDISC_DO, SocketFake_LastSetSockOptValue(IPPROTO_IP, IP_MTU_DISCOVER));
    CHECK_FALSE(SocketFake_HasSetSockOpt(IPPROTO_IPV6, IPV6_MTU_DISCOVER));
}

TEST(SolidSyslogPosixDualStackDatagram, AnIpv6SocketHasIpv6PathMtuDiscoveryTurnedOn)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(IPV6_PMTUDISC_DO, SocketFake_LastSetSockOptValue(IPPROTO_IPV6, IPV6_MTU_DISCOVER));
    CHECK_FALSE(SocketFake_HasSetSockOpt(IPPROTO_IP, IP_MTU_DISCOVER));
}

TEST(SolidSyslogPosixDualStackDatagram, SendToCallsSendtoOnce)
{
    OpenAndSendTo(ipv4);
    CALLED_FAKE(SocketFake_Sendto, ONCE);
}

TEST(SolidSyslogPosixDualStackDatagram, SendToPassesBuffer)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_MESSAGE, SocketFake_LastBufAsString());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToPassesLength)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(TEST_MESSAGE_LEN, SocketFake_LastLen());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToPassesFlagsZero)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(0, SocketFake_LastFlags());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToPassesSocketFd)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(SocketFake_SocketFd(), SocketFake_LastSendtoFd());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToAnIpv4DestinationPassesItsHost)
{
    OpenAndSendTo(ipv4);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, SocketFake_LastAddrAsString());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToAnIpv4DestinationPassesItsPort)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(TEST_PORT, SocketFake_LastPort());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToAnIpv4DestinationPassesAddrlenOfSockaddrIn)
{
    OpenAndSendTo(ipv4);
    LONGS_EQUAL(sizeof(struct sockaddr_in), SocketFake_LastAddrLen());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToAnIpv6DestinationPassesItsHost)
{
    OpenAndSendTo(ipv6);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, SocketFake_LastAddrAsString());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToAnIpv6DestinationPassesItsPort)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(TEST_PORT, SocketFake_LastPort());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToAnIpv6DestinationPassesItsScope)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(TEST_IPV6_SCOPE, SocketFake_LastAddrScopeId());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToAnIpv6DestinationPassesAddrlenOfSockaddrIn6)
{
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(sizeof(struct sockaddr_in6), SocketFake_LastAddrLen());
}

TEST(SolidSyslogPosixDualStackDatagram, SendToReturnsSentOnSuccess)
{
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogPosixDualStackDatagram, SendToReturnsFailedOnSendtoFailure)
{
    SocketFake_SetSendtoFails(true);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogPosixDualStackDatagram, SendToReturnsOversizeOnEmsgsize)
{
    SocketFake_FailNextSendtoWithErrno(EMSGSIZE);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE, OpenAndSendTo(ipv6));
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadBeforeAnySendIsTheSmallerUnknownPathPayload)
{
    SolidSyslogDatagram_Open(datagram);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
    CALLED_FAKE(SocketFake_GetSockOpt, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadOfAConnectedIpv4SocketComesFromItsPathMtu)
{
    OpenAndSendTo(ipv4);
    SocketFake_SetIpMtu(TEST_MTU);
    LONGS_EQUAL(SolidSyslogUdpPayload_FromMtu(TEST_MTU, false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadOfAConnectedIpv4SocketAsksForTheIpv4PathMtu)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_MaxPayload(datagram);
    CALLED_FAKE(SocketFake_GetSockOpt, ONCE);
    LONGS_EQUAL(IPPROTO_IP, SocketFake_LastGetSockOptLevel());
    LONGS_EQUAL(IP_MTU, SocketFake_LastGetSockOptOptname());
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadOfAConnectedIpv6SocketComesFromItsPathMtu)
{
    OpenAndSendTo(ipv6);
    SocketFake_SetIpv6Mtu(TEST_MTU);
    LONGS_EQUAL(SolidSyslogUdpPayload_FromMtu(TEST_MTU, true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadOfAConnectedIpv6SocketAsksForTheIpv6PathMtu)
{
    OpenAndSendTo(ipv6);
    SolidSyslogDatagram_MaxPayload(datagram);
    CALLED_FAKE(SocketFake_GetSockOpt, ONCE);
    LONGS_EQUAL(IPPROTO_IPV6, SocketFake_LastGetSockOptLevel());
    LONGS_EQUAL(IPV6_MTU, SocketFake_LastGetSockOptOptname());
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadFallsBackToTheIpv4UnknownPathPayloadWhenItsLookupFails)
{
    OpenAndSendTo(ipv4);
    SocketFake_SetIpMtuLookupFails(true);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadFallsBackToTheIpv6UnknownPathPayloadWhenItsLookupFails)
{
    OpenAndSendTo(ipv6);
    SocketFake_SetIpv6MtuLookupFails(true);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadFallsBackWhenThePathMtuIsNotPositive)
{
    OpenAndSendTo(ipv6);
    SocketFake_SetIpv6Mtu(0);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadOfAnIpv6SocketThatCouldNotConnectIsTheIpv6UnknownPathPayload)
{
    SocketFake_SetConnectFails(true);
    OpenAndSendTo(ipv6);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(true), SolidSyslogDatagram_MaxPayload(datagram));
    CALLED_FAKE(SocketFake_GetSockOpt, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagram, CloseClosesTheSocketItHolds)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);
    CALLED_FAKE(SocketFake_Close, ONCE);
    LONGS_EQUAL(SocketFake_SocketFd(), SocketFake_LastClosedFd());
}

TEST(SolidSyslogPosixDualStackDatagram, CloseOfADatagramThatTookNoSocketClosesNothing)
{
    SolidSyslogDatagram_Open(datagram);
    SolidSyslogDatagram_Close(datagram);
    CALLED_FAKE(SocketFake_Close, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagram, SendToFailsOnceClosed)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED, SendTo(ipv4));
}

TEST(SolidSyslogPosixDualStackDatagram, AReopenedDatagramTakesItsSocketInTheFamilyOfItsNewDestination)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);

    OpenAndSendTo(ipv6);

    LONGS_EQUAL(2, SocketFake_SocketCallCount());
    LONGS_EQUAL(AF_INET6, SocketFake_SocketDomain());
}

TEST(SolidSyslogPosixDualStackDatagram, AReopenedDatagramConnectsAgain)
{
    OpenAndSendTo(ipv4);
    SolidSyslogDatagram_Close(datagram);

    OpenAndSendTo(ipv6);

    LONGS_EQUAL(2, SocketFake_ConnectCallCount());
}

TEST(SolidSyslogPosixDualStackDatagram, MaxPayloadOfAClosedDatagramIsTheSmallerUnknownPathPayloadAgain)
{
    OpenAndSendTo(ipv6);
    SolidSyslogDatagram_Close(datagram);
    LONGS_EQUAL(SolidSyslogUdpPayload_UnknownPath(false), SolidSyslogDatagram_MaxPayload(datagram));
}

TEST(SolidSyslogPosixDualStackDatagram, DestroyClosesTheSocketItHolds)
{
    OpenAndSendTo(ipv4);

    SolidSyslogPosixDualStackDatagram_Destroy(datagram);
    datagram = SolidSyslogPosixDualStackDatagram_Create();

    CALLED_FAKE(SocketFake_Close, ONCE);
}

TEST(SolidSyslogPosixDualStackDatagram, TheErrorSourceNamesItsDetailsThroughDatagramErrors)
{
    CHECK(SolidSyslogDatagramErrors_Name == SolidSyslogPosixDualStackDatagramErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogPosixDualStackDatagramPool)
{
    struct SolidSyslogDatagram* pooled[SOLIDSYSLOG_DATAGRAM_POOL_SIZE] = {};
    struct SolidSyslogDatagram* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogPosixDualStackDatagram_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogPosixDualStackDatagram_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogPosixDualStackDatagram_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogPosixDualStackDatagramPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogPosixDualStackDatagram_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogPosixDualStackDatagramPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogPosixDualStackDatagram_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogPosixDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_DATAGRAM_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogPosixDualStackDatagramPool, FallbackSendToReturnsSent)
{
    FillPool();
    overflow = SolidSyslogPosixDualStackDatagram_Create();

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT, SolidSyslogDatagram_SendTo(overflow, "x", 1, nullptr));
}

TEST(SolidSyslogPosixDualStackDatagramPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogPosixDualStackDatagram_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogPosixDualStackDatagramPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogPosixDualStackDatagram_Create();

    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_DATAGRAM_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogPosixDualStackDatagramPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogPosixDualStackDatagram_Create();
    ConfigLockFake_Install();

    SolidSyslogPosixDualStackDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogPosixDualStackDatagramPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogDatagram stranger = {};

    SolidSyslogPosixDualStackDatagram_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogPosixDualStackDatagramPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogDatagram stranger = {};

    SolidSyslogPosixDualStackDatagram_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogPosixDualStackDatagramPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogPosixDualStackDatagram_Create();
    SolidSyslogPosixDualStackDatagram_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogPosixDualStackDatagram_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixDualStackDatagramErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_DATAGRAM_ERROR_UNKNOWN_DESTROY
    );
}
