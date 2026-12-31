#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;
#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolver.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogWinsockAddress.h"
#include "SolidSyslogWinsockAddressPrivate.h"
#include "SolidSyslogWinsockResolver.h"
#include "SolidSyslogWinsockResolverErrors.h"
#include "SolidSyslogWinsockResolverInternal.h"
#include "SolidSyslogResolverErrors.h"
#include "SolidSyslogError.h"
#include "WinsockFake.h"
#include <cstdint>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

// clang-format off
static const char* const TEST_HOST                = "collector.example";
static const uint16_t    TEST_PORT                = 514;
static const uint16_t    TEST_ALTERNATE_PORT      = 9999;
static const char* const TEST_IPV4_ADDRESS        = "192.0.2.1";
static const char* const TEST_SECOND_IPV4_ADDRESS = "192.0.2.2";
static const char* const TEST_IPV6_ADDRESS        = "2001:db8::1";
static const char* const TEST_SECOND_IPV6_ADDRESS = "2001:db8::2";
static const char* const TEST_ZONED_IPV6_ADDRESS  = "fe80::1%3";
static const unsigned    TEST_ZONE                = 3U;
static const char* const TEST_SAME_IN_OTHER_ZONE  = "fe80::1%4";
static const unsigned    TEST_OTHER_ZONE          = 4U;
// clang-format on

// clang-format off
TEST_GROUP(SolidSyslogWinsockResolver)
{
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogAddress*  result   = nullptr;

    void setup() override
    {
        WinsockFake_Reset();
        UT_PTR_SET(Winsock_getaddrinfo, WinsockFake_getaddrinfo);
        UT_PTR_SET(Winsock_freeaddrinfo, WinsockFake_freeaddrinfo);
        resolver = SolidSyslogWinsockResolver_Create();
        result   = SolidSyslogWinsockAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogWinsockAddress_Destroy(result);
        SolidSyslogWinsockResolver_Destroy(resolver);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of what was written resolves for that alone
    bool Resolve(uint16_t port = TEST_PORT, enum SolidSyslogTransport transport = SOLIDSYSLOG_TRANSPORT_UDP) const
    {
        return SolidSyslogResolver_Resolve(resolver, transport, TEST_HOST, port, SOLIDSYSLOG_ADDRESS_CHOICE_FIRST, result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of how the host was looked up resolves for that alone
    bool ResolveHost(const char* host) const
    {
        return SolidSyslogResolver_Resolve(resolver, SOLIDSYSLOG_TRANSPORT_UDP, host, TEST_PORT, SOLIDSYSLOG_ADDRESS_CHOICE_FIRST, result);
    }

    // Against the address the result holds, as a sender asks after it has resolved once.
    void ResolveNext() const
    {
        ResolveChoosing(SOLIDSYSLOG_ADDRESS_CHOICE_NEXT);
    }

    void ResolveSame() const
    {
        ResolveChoosing(SOLIDSYSLOG_ADDRESS_CHOICE_SAME);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of which address was written resolves for that alone
    bool ResolveChoosing(enum SolidSyslogAddressChoice choice) const
    {
        return SolidSyslogResolver_Resolve(resolver, SOLIDSYSLOG_TRANSPORT_TCP, TEST_HOST, TEST_PORT, choice, result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    struct sockaddr_in Ipv4Result() const
    {
        struct sockaddr_in sin = {};
        memcpy(&sin, SolidSyslogWinsockAddress_AsConstSockaddr(result), sizeof(sin));
        return sin;
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    const struct sockaddr_in6* Ipv6Result() const
    {
        return SolidSyslogWinsockAddress_AsConstSockaddrIn6(result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    int ResultFamily() const
    {
        return SolidSyslogWinsockAddress_AsConstSockaddr(result)->sa_family;
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    const char* ResultAsString() const
    {
        static char text[INET6_ADDRSTRLEN];
        if (SolidSyslogWinsockAddress_IsIpv6(result))
        {
            inet_ntop(AF_INET6, &Ipv6Result()->sin6_addr, text, sizeof(text));
        }
        else
        {
            struct sockaddr_in sin = Ipv4Result();
            inet_ntop(AF_INET, &sin.sin_addr, text, sizeof(text));
        }
        return text;
    }
};

// clang-format on

TEST(SolidSyslogWinsockResolver, CreateDestroyWorksWithoutCrashing)
{
}

TEST(SolidSyslogWinsockResolver, GetAddrInfoCalledWithHostArgument)
{
    Resolve();
    STRCMP_EQUAL(TEST_HOST, WinsockFake_LastGetAddrInfoHostname());
}

TEST(SolidSyslogWinsockResolver, AnIpv6LiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockResolver, AnIpv4LiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_IPV4_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockResolver, AZonedLiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_ZONED_IPV6_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockResolver, ALiteralIsLookedUpOnce)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    CALLED_FAKE(WinsockFake_GetAddrInfo, ONCE);
}

TEST(SolidSyslogWinsockResolver, ANameIsLookedUpOnceItIsFoundNotToBeALiteral)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    CALLED_FAKE(WinsockFake_GetAddrInfo, TWICE);
}

TEST(SolidSyslogWinsockResolver, ALiteralResolvesToItself)
{
    CHECK_TRUE(ResolveHost(TEST_IPV4_ADDRESS));
}

TEST(SolidSyslogWinsockResolver, AnIpv4LiteralIsStoredAsItsOwnAddress)
{
    ResolveHost(TEST_IPV4_ADDRESS);
    LONGS_EQUAL(AF_INET, ResultFamily());
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, AnIpv6LiteralIsStoredAsItsOwnAddress)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    LONGS_EQUAL(AF_INET6, ResultFamily());
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, AZonedLiteralIsStoredWithItsZone)
{
    ResolveHost(TEST_ZONED_IPV6_ADDRESS);
    LONGS_EQUAL(TEST_ZONE, Ipv6Result()->sin6_scope_id);
}

TEST(SolidSyslogWinsockResolver, AnEmptyHostDoesNotResolve)
{
    CHECK_FALSE(ResolveHost(""));
}

TEST(SolidSyslogWinsockResolver, AnEmptyHostIsNotLookedUp)
{
    ResolveHost("");
    CALLED_FAKE(WinsockFake_GetAddrInfo, NEVER);
}

TEST(SolidSyslogWinsockResolver, AsksForEitherFamily)
{
    Resolve();
    LONGS_EQUAL(AF_UNSPEC, WinsockFake_LastGetAddrInfoFamily());
}

TEST(SolidSyslogWinsockResolver, ANameIsLookedUpOnlyInFamiliesTheDeviceHasAnAddressIn)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    LONGS_EQUAL(AI_ADDRCONFIG, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockResolver, ANameThatLookupRefusesIsLookedUpInEveryFamily)
{
    WinsockFake_SetGetAddrInfoRefusesFlags(AI_ADDRCONFIG);
    Resolve();
    LONGS_EQUAL(0, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockResolver, ANameFoundInEveryFamilyResolves)
{
    WinsockFake_SetGetAddrInfoRefusesFlags(AI_ADDRCONFIG);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    CHECK_TRUE(Resolve());
}

TEST(SolidSyslogWinsockResolver, ANameNoLookupFindsIsLookedUpThreeTimes)
{
    Resolve();
    CALLED_FAKE(WinsockFake_GetAddrInfo, THRICE);
}

TEST(SolidSyslogWinsockResolver, UdpTransportPassesDatagramSocktype)
{
    Resolve(TEST_PORT, SOLIDSYSLOG_TRANSPORT_UDP);
    LONGS_EQUAL(SOCK_DGRAM, WinsockFake_LastGetAddrInfoSocktype());
}

TEST(SolidSyslogWinsockResolver, TcpTransportPassesStreamSocktype)
{
    Resolve(TEST_PORT, SOLIDSYSLOG_TRANSPORT_TCP);
    LONGS_EQUAL(SOCK_STREAM, WinsockFake_LastGetAddrInfoSocktype());
}

TEST(SolidSyslogWinsockResolver, AnIpv4AnswerResolves)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    CHECK_TRUE(Resolve());
}

TEST(SolidSyslogWinsockResolver, AnIpv4AnswerIsStoredAsAnIpv4Address)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    LONGS_EQUAL(AF_INET, Ipv4Result().sin_family);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, AnIpv4AnswerTakesThePortArgument)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve(TEST_ALTERNATE_PORT);
    LONGS_EQUAL(TEST_ALTERNATE_PORT, ntohs(Ipv4Result().sin_port));
}

TEST(SolidSyslogWinsockResolver, AnIpv6AnswerResolves)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    CHECK_TRUE(Resolve());
}

TEST(SolidSyslogWinsockResolver, AnIpv6AnswerIsStoredAsAnIpv6Address)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    LONGS_EQUAL(AF_INET6, Ipv6Result()->sin6_family);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, AnIpv6AnswerTakesThePortArgument)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve(TEST_ALTERNATE_PORT);
    LONGS_EQUAL(TEST_ALTERNATE_PORT, ntohs(Ipv6Result()->sin6_port));
}

TEST(SolidSyslogWinsockResolver, AnIpv6AnswerKeepsTheZoneItsLiteralNamed)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_ZONED_IPV6_ADDRESS);
    Resolve();
    LONGS_EQUAL(TEST_ZONE, Ipv6Result()->sin6_scope_id);
}

TEST(SolidSyslogWinsockResolver, AnIpv4AnswerIsTakenWhenItIsAnsweredFirst)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, AnIpv6AnswerIsTakenWhenItIsAnsweredFirst)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TheFirstOfSeveralIpv4AnswersIsTaken)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV4_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TheFirstOfSeveralIpv6AnswersIsTaken)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV6_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, AnAnswerInNeitherFamilyIsPassedOverForOneThatFollows)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TheNextAddressIsTheOneAfterTheOneHeld)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    ResolveNext();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TheNextAddressFollowsTheOneHeldWhereverTheLookupNowGivesIt)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV6_ADDRESS);
    Resolve();
    WinsockFake_ForgetGetAddrInfoAnswers();
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    ResolveNext();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TheNextAddressAfterTheLastIsTheFirst)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    ResolveNext();
    ResolveNext();
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TheNextAddressPassesOverAnAnswerThatRepeatsTheOneHeld)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV4_ADDRESS);
    Resolve();
    ResolveNext();
    STRCMP_EQUAL(TEST_SECOND_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TheNextAddressOfAHostWithOneIsThatOne)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    CHECK_TRUE(ResolveChoosing(SOLIDSYSLOG_ADDRESS_CHOICE_NEXT));
}

TEST(SolidSyslogWinsockResolver, TheNextAddressIsTheFirstWhereTheHostNoLongerHasTheOneHeld)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    WinsockFake_ForgetGetAddrInfoAnswers();
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV6_ADDRESS);
    ResolveNext();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TwoIpv4AddressesAreToldApart)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV4_ADDRESS);
    Resolve();
    ResolveNext();
    STRCMP_EQUAL(TEST_SECOND_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, TwoIpv6AddressesAreToldApart)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV6_ADDRESS);
    Resolve();
    ResolveNext();
    STRCMP_EQUAL(TEST_SECOND_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, OneIpv6AddressInTwoZonesIsToldApart)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_ZONED_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SAME_IN_OTHER_ZONE);
    Resolve();
    ResolveNext();
    LONGS_EQUAL(TEST_OTHER_ZONE, Ipv6Result()->sin6_scope_id);
}

TEST(SolidSyslogWinsockResolver, TheSameAddressIsTheOneHeldWhereTheHostStillHasIt)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    ResolveNext();
    ResolveSame();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockResolver, AnAnswerInNeitherFamilyIsNotTakenForTheAddressHeld)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_UNSPEC);
    CHECK_FALSE(ResolveChoosing(SOLIDSYSLOG_ADDRESS_CHOICE_SAME));
}

TEST(SolidSyslogWinsockResolver, AnAnswerInNeitherFamilyDoesNotResolve)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    CHECK_FALSE(Resolve());
}

TEST(SolidSyslogWinsockResolver, AnAnswerInNeitherFamilyIsReported)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    ErrorHandlerFake_Install(nullptr);

    Resolve();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogWinsockResolverErrorSource,
        SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
        SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
    );
}

TEST(SolidSyslogWinsockResolver, AnAnswerInNeitherFamilyLeavesTheAddressUnwritten)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    Resolve();
    struct sockaddr_in6 zeroes = {};
    MEMCMP_EQUAL(&zeroes, Ipv6Result(), sizeof(zeroes));
}

TEST(SolidSyslogWinsockResolver, AnAnswerInNeitherFamilyIsStillFreed)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    Resolve();
    CALLED_FAKE(WinsockFake_FreeAddrInfo, ONCE);
}

TEST(SolidSyslogWinsockResolver, ReturnsFalseWhenGetAddrInfoFails)
{
    WinsockFake_SetGetAddrInfoFails(true);
    CHECK_FALSE(Resolve());
}

TEST(SolidSyslogWinsockResolver, AFailedLookupIsNotReportedByTheResolver)
{
    WinsockFake_SetGetAddrInfoFails(true);
    ErrorHandlerFake_Install(nullptr);

    Resolve();

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogWinsockResolver, DoesNotFreeAddrInfoWhenGetAddrInfoFails)
{
    WinsockFake_SetGetAddrInfoFails(true);
    Resolve();
    CALLED_FAKE(WinsockFake_FreeAddrInfo, NEVER);
}

TEST(SolidSyslogWinsockResolver, FreesAddrInfoOnSuccess)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    CALLED_FAKE(WinsockFake_FreeAddrInfo, ONCE);
}

TEST(SolidSyslogWinsockResolver, TheErrorSourceNamesItsDetailsThroughResolverErrors)
{
    CHECK(SolidSyslogResolverErrors_Name == SolidSyslogWinsockResolverErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogWinsockResolverPool)
{
    struct SolidSyslogResolver* pooled[SOLIDSYSLOG_RESOLVER_POOL_SIZE] = {};
    struct SolidSyslogResolver* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogWinsockResolver_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogWinsockResolver_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogWinsockResolver_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogWinsockResolverPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogWinsockResolver_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogWinsockResolverPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogWinsockResolver_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogWinsockResolverErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogWinsockResolverPool, FallbackResolveReturnsFalse)
{
    FillPool();
    overflow = SolidSyslogWinsockResolver_Create();

    struct SolidSyslogAddress* fallbackResult = SolidSyslogWinsockAddress_Create();
    CHECK_FALSE(SolidSyslogResolver_Resolve(
        overflow,
        SOLIDSYSLOG_TRANSPORT_UDP,
        TEST_HOST,
        TEST_PORT,
        SOLIDSYSLOG_ADDRESS_CHOICE_FIRST,
        fallbackResult
    ));
    SolidSyslogWinsockAddress_Destroy(fallbackResult);
}

TEST(SolidSyslogWinsockResolverPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogWinsockResolver_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockResolverPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogWinsockResolver_Create();

    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogWinsockResolverPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogWinsockResolver_Create();
    ConfigLockFake_Install();

    SolidSyslogWinsockResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockResolverPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogResolver stranger = {};

    SolidSyslogWinsockResolver_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogWinsockResolverPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogResolver stranger = {};

    SolidSyslogWinsockResolver_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogWinsockResolverPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogWinsockResolver_Create();
    SolidSyslogWinsockResolver_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogWinsockResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}
