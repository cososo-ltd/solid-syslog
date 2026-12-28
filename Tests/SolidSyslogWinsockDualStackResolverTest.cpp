#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;
#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolver.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogWinsockAddress.h"
#include "SolidSyslogWinsockAddressPrivate.h"
#include "SolidSyslogWinsockDualStackResolver.h"
#include "SolidSyslogWinsockDualStackResolverErrors.h"
#include "SolidSyslogWinsockDualStackResolverInternal.h"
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
// clang-format on

// clang-format off
TEST_GROUP(SolidSyslogWinsockDualStackResolver)
{
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogAddress*  result   = nullptr;

    void setup() override
    {
        WinsockFake_Reset();
        UT_PTR_SET(WinsockDualStackResolver_getaddrinfo, WinsockFake_getaddrinfo);
        UT_PTR_SET(WinsockDualStackResolver_freeaddrinfo, WinsockFake_freeaddrinfo);
        resolver = SolidSyslogWinsockDualStackResolver_Create();
        result   = SolidSyslogWinsockAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogWinsockAddress_Destroy(result);
        SolidSyslogWinsockDualStackResolver_Destroy(resolver);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of what was written resolves for that alone
    bool Resolve(uint16_t port = TEST_PORT, enum SolidSyslogTransport transport = SOLIDSYSLOG_TRANSPORT_UDP) const
    {
        return SolidSyslogResolver_Resolve(resolver, transport, TEST_HOST, port, result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of how the host was looked up resolves for that alone
    bool ResolveHost(const char* host) const
    {
        return SolidSyslogResolver_Resolve(resolver, SOLIDSYSLOG_TRANSPORT_UDP, host, TEST_PORT, result);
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

TEST(SolidSyslogWinsockDualStackResolver, CreateDestroyWorksWithoutCrashing)
{
}

TEST(SolidSyslogWinsockDualStackResolver, GetAddrInfoCalledWithHostArgument)
{
    Resolve();
    STRCMP_EQUAL(TEST_HOST, WinsockFake_LastGetAddrInfoHostname());
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv6LiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv4LiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_IPV4_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockDualStackResolver, AZonedLiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_ZONED_IPV6_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockDualStackResolver, ALiteralIsLookedUpOnce)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    CALLED_FAKE(WinsockFake_GetAddrInfo, ONCE);
}

TEST(SolidSyslogWinsockDualStackResolver, ANameIsLookedUpOnceItIsFoundNotToBeALiteral)
{
    Resolve();
    CALLED_FAKE(WinsockFake_GetAddrInfo, TWICE);
}

TEST(SolidSyslogWinsockDualStackResolver, ALiteralResolvesToItself)
{
    CHECK_TRUE(ResolveHost(TEST_IPV4_ADDRESS));
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv4LiteralIsStoredAsItsOwnAddress)
{
    ResolveHost(TEST_IPV4_ADDRESS);
    LONGS_EQUAL(AF_INET, ResultFamily());
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv6LiteralIsStoredAsItsOwnAddress)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    LONGS_EQUAL(AF_INET6, ResultFamily());
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockDualStackResolver, AZonedLiteralIsStoredWithItsZone)
{
    ResolveHost(TEST_ZONED_IPV6_ADDRESS);
    LONGS_EQUAL(TEST_ZONE, Ipv6Result()->sin6_scope_id);
}

TEST(SolidSyslogWinsockDualStackResolver, AnEmptyHostDoesNotResolve)
{
    CHECK_FALSE(ResolveHost(""));
}

TEST(SolidSyslogWinsockDualStackResolver, AnEmptyHostIsNotLookedUp)
{
    ResolveHost("");
    CALLED_FAKE(WinsockFake_GetAddrInfo, NEVER);
}

TEST(SolidSyslogWinsockDualStackResolver, AsksForEitherFamily)
{
    Resolve();
    LONGS_EQUAL(AF_UNSPEC, WinsockFake_LastGetAddrInfoFamily());
}

TEST(SolidSyslogWinsockDualStackResolver, ANameIsLookedUpOnlyInFamiliesTheDeviceHasAnAddressIn)
{
    Resolve();
    LONGS_EQUAL(AI_ADDRCONFIG, WinsockFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogWinsockDualStackResolver, UdpTransportPassesDatagramSocktype)
{
    Resolve(TEST_PORT, SOLIDSYSLOG_TRANSPORT_UDP);
    LONGS_EQUAL(SOCK_DGRAM, WinsockFake_LastGetAddrInfoSocktype());
}

TEST(SolidSyslogWinsockDualStackResolver, TcpTransportPassesStreamSocktype)
{
    Resolve(TEST_PORT, SOLIDSYSLOG_TRANSPORT_TCP);
    LONGS_EQUAL(SOCK_STREAM, WinsockFake_LastGetAddrInfoSocktype());
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv4AnswerResolves)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    CHECK_TRUE(Resolve());
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv4AnswerIsStoredAsAnIpv4Address)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    LONGS_EQUAL(AF_INET, Ipv4Result().sin_family);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv4AnswerTakesThePortArgument)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve(TEST_ALTERNATE_PORT);
    LONGS_EQUAL(TEST_ALTERNATE_PORT, ntohs(Ipv4Result().sin_port));
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv6AnswerResolves)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    CHECK_TRUE(Resolve());
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv6AnswerIsStoredAsAnIpv6Address)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    LONGS_EQUAL(AF_INET6, Ipv6Result()->sin6_family);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv6AnswerTakesThePortArgument)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve(TEST_ALTERNATE_PORT);
    LONGS_EQUAL(TEST_ALTERNATE_PORT, ntohs(Ipv6Result()->sin6_port));
}

TEST(SolidSyslogWinsockDualStackResolver, AnIpv6AnswerKeepsTheZoneItsLiteralNamed)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_ZONED_IPV6_ADDRESS);
    Resolve();
    LONGS_EQUAL(TEST_ZONE, Ipv6Result()->sin6_scope_id);
}

TEST(SolidSyslogWinsockDualStackResolver, Ipv4IsPreferredWhenItIsAnsweredFirst)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockDualStackResolver, Ipv4IsPreferredWhenItIsAnsweredAfterIpv6)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockDualStackResolver, TheFirstOfSeveralIpv4AnswersIsTaken)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV4_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockDualStackResolver, TheFirstOfSeveralIpv6AnswersIsTaken)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    WinsockFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV6_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogWinsockDualStackResolver, AnAnswerInNeitherFamilyDoesNotResolve)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    CHECK_FALSE(Resolve());
}

TEST(SolidSyslogWinsockDualStackResolver, AnAnswerInNeitherFamilyIsReported)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    ErrorHandlerFake_Install(nullptr);

    Resolve();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogWinsockDualStackResolverErrorSource,
        SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
        SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
    );
}

TEST(SolidSyslogWinsockDualStackResolver, AnAnswerInNeitherFamilyLeavesTheAddressUnwritten)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    Resolve();
    struct sockaddr_in6 zeroes = {};
    MEMCMP_EQUAL(&zeroes, Ipv6Result(), sizeof(zeroes));
}

TEST(SolidSyslogWinsockDualStackResolver, AnAnswerInNeitherFamilyIsStillFreed)
{
    WinsockFake_AddGetAddrInfoAnswerOfFamily(AF_IPX);
    Resolve();
    CALLED_FAKE(WinsockFake_FreeAddrInfo, ONCE);
}

TEST(SolidSyslogWinsockDualStackResolver, ReturnsFalseWhenGetAddrInfoFails)
{
    WinsockFake_SetGetAddrInfoFails(true);
    CHECK_FALSE(Resolve());
}

TEST(SolidSyslogWinsockDualStackResolver, AFailedLookupIsNotReportedByTheResolver)
{
    WinsockFake_SetGetAddrInfoFails(true);
    ErrorHandlerFake_Install(nullptr);

    Resolve();

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogWinsockDualStackResolver, DoesNotFreeAddrInfoWhenGetAddrInfoFails)
{
    WinsockFake_SetGetAddrInfoFails(true);
    Resolve();
    CALLED_FAKE(WinsockFake_FreeAddrInfo, NEVER);
}

TEST(SolidSyslogWinsockDualStackResolver, FreesAddrInfoOnSuccess)
{
    WinsockFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    CALLED_FAKE(WinsockFake_FreeAddrInfo, ONCE);
}

TEST(SolidSyslogWinsockDualStackResolver, TheErrorSourceNamesItsDetailsThroughResolverErrors)
{
    CHECK(SolidSyslogResolverErrors_Name == SolidSyslogWinsockDualStackResolverErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogWinsockDualStackResolverPool)
{
    struct SolidSyslogResolver* pooled[SOLIDSYSLOG_RESOLVER_POOL_SIZE] = {};
    struct SolidSyslogResolver* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogWinsockDualStackResolver_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogWinsockDualStackResolver_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogWinsockDualStackResolver_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogWinsockDualStackResolverPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogWinsockDualStackResolver_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogWinsockDualStackResolverPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogWinsockDualStackResolver_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogWinsockDualStackResolverErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogWinsockDualStackResolverPool, FallbackResolveReturnsFalse)
{
    FillPool();
    overflow = SolidSyslogWinsockDualStackResolver_Create();

    struct SolidSyslogAddress* fallbackResult = SolidSyslogWinsockAddress_Create();
    CHECK_FALSE(SolidSyslogResolver_Resolve(overflow, SOLIDSYSLOG_TRANSPORT_UDP, TEST_HOST, TEST_PORT, fallbackResult));
    SolidSyslogWinsockAddress_Destroy(fallbackResult);
}

TEST(SolidSyslogWinsockDualStackResolverPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogWinsockDualStackResolver_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockDualStackResolverPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogWinsockDualStackResolver_Create();

    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogWinsockDualStackResolverPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogWinsockDualStackResolver_Create();
    ConfigLockFake_Install();

    SolidSyslogWinsockDualStackResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockDualStackResolverPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogResolver stranger = {};

    SolidSyslogWinsockDualStackResolver_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogWinsockDualStackResolverPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogResolver stranger = {};

    SolidSyslogWinsockDualStackResolver_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockDualStackResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogWinsockDualStackResolverPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogWinsockDualStackResolver_Create();
    SolidSyslogWinsockDualStackResolver_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogWinsockDualStackResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockDualStackResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}
