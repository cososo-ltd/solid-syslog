#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <cstdint>

#include "ConfigLockFake.h"
#include "CppUTest/TestHarness.h"
#include "ErrorHandlerFake.h"
#include "SocketFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPosixAddress.h"
#include "SolidSyslogPosixAddressPrivate.h"
#include "SolidSyslogPosixResolver.h"
#include "SolidSyslogPosixResolverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolver.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogResolverErrors.h"
#include "SolidSyslogError.h"
#include "TestUtils.h"

using namespace CososoTesting;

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
TEST_GROUP(SolidSyslogPosixResolver)
{
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogAddress*  result   = nullptr;

    void setup() override
    {
        SocketFake_Reset();
        resolver = SolidSyslogPosixResolver_Create();
        result   = SolidSyslogPosixAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogPosixAddress_Destroy(result);
        SolidSyslogPosixResolver_Destroy(resolver);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of what was written resolves for that alone
    bool Resolve(uint16_t port = TEST_PORT, enum SolidSyslogTransport transport = SOLIDSYSLOG_TRANSPORT_UDP) const
    {
        return SolidSyslogResolver_Resolve(resolver, transport, TEST_HOST, port, 0U, result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of how the host was looked up resolves for that alone
    bool ResolveHost(const char* host) const
    {
        return SolidSyslogResolver_Resolve(resolver, SOLIDSYSLOG_TRANSPORT_UDP, host, TEST_PORT, 0U, result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of which answer was written resolves for that alone
    bool ResolveAt(uint8_t position) const
    {
        return SolidSyslogResolver_Resolve(resolver, SOLIDSYSLOG_TRANSPORT_TCP, TEST_HOST, TEST_PORT, position, result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    struct sockaddr_in Ipv4Result() const
    {
        struct sockaddr_in sin = {};
        memcpy(&sin, SolidSyslogPosixAddress_AsConstSockaddr(result), sizeof(sin));
        return sin;
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    const struct sockaddr_in6* Ipv6Result() const
    {
        return SolidSyslogPosixAddress_AsConstSockaddrIn6(result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    int ResultFamily() const
    {
        return SolidSyslogPosixAddress_AsConstSockaddr(result)->sa_family;
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    const char* ResultAsString() const
    {
        static char text[INET6_ADDRSTRLEN];
        if (SolidSyslogPosixAddress_IsIpv6(result))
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

TEST(SolidSyslogPosixResolver, CreateDestroyWorksWithoutCrashing)
{
}

TEST(SolidSyslogPosixResolver, GetAddrInfoCalledWithHostArgument)
{
    Resolve();
    STRCMP_EQUAL(TEST_HOST, SocketFake_LastGetAddrInfoHostname());
}

TEST(SolidSyslogPosixResolver, AnIpv6LiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, SocketFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogPosixResolver, AnIpv4LiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_IPV4_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, SocketFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogPosixResolver, AZonedLiteralIsLookedUpAsWritten)
{
    ResolveHost(TEST_ZONED_IPV6_ADDRESS);
    LONGS_EQUAL(AI_NUMERICHOST, SocketFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogPosixResolver, ALiteralIsLookedUpOnce)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    CALLED_FAKE(SocketFake_GetAddrInfo, ONCE);
}

TEST(SolidSyslogPosixResolver, ANameIsLookedUpOnceItIsFoundNotToBeALiteral)
{
    Resolve();
    CALLED_FAKE(SocketFake_GetAddrInfo, TWICE);
}

TEST(SolidSyslogPosixResolver, ALiteralResolvesToItself)
{
    CHECK_TRUE(ResolveHost(TEST_IPV4_ADDRESS));
}

TEST(SolidSyslogPosixResolver, AnIpv4LiteralIsStoredAsItsOwnAddress)
{
    ResolveHost(TEST_IPV4_ADDRESS);
    LONGS_EQUAL(AF_INET, ResultFamily());
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AnIpv6LiteralIsStoredAsItsOwnAddress)
{
    ResolveHost(TEST_IPV6_ADDRESS);
    LONGS_EQUAL(AF_INET6, ResultFamily());
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AZonedLiteralIsStoredWithItsZone)
{
    ResolveHost(TEST_ZONED_IPV6_ADDRESS);
    LONGS_EQUAL(TEST_ZONE, Ipv6Result()->sin6_scope_id);
}

TEST(SolidSyslogPosixResolver, AsksForEitherFamily)
{
    Resolve();
    LONGS_EQUAL(AF_UNSPEC, SocketFake_LastGetAddrInfoFamily());
}

TEST(SolidSyslogPosixResolver, ANameIsLookedUpOnlyInFamiliesTheDeviceHasAnAddressIn)
{
    Resolve();
    LONGS_EQUAL(AI_ADDRCONFIG, SocketFake_LastGetAddrInfoFlags());
}

TEST(SolidSyslogPosixResolver, UdpTransportPassesDatagramSocktype)
{
    Resolve(TEST_PORT, SOLIDSYSLOG_TRANSPORT_UDP);
    LONGS_EQUAL(SOCK_DGRAM, SocketFake_LastGetAddrInfoSocktype());
}

TEST(SolidSyslogPosixResolver, TcpTransportPassesStreamSocktype)
{
    Resolve(TEST_PORT, SOLIDSYSLOG_TRANSPORT_TCP);
    LONGS_EQUAL(SOCK_STREAM, SocketFake_LastGetAddrInfoSocktype());
}

TEST(SolidSyslogPosixResolver, AnIpv4AnswerResolves)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    CHECK_TRUE(Resolve());
}

TEST(SolidSyslogPosixResolver, AnIpv4AnswerIsStoredAsAnIpv4Address)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    LONGS_EQUAL(AF_INET, Ipv4Result().sin_family);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AnIpv4AnswerTakesThePortArgument)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve(TEST_ALTERNATE_PORT);
    LONGS_EQUAL(TEST_ALTERNATE_PORT, ntohs(Ipv4Result().sin_port));
}

TEST(SolidSyslogPosixResolver, AnIpv6AnswerResolves)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    CHECK_TRUE(Resolve());
}

TEST(SolidSyslogPosixResolver, AnIpv6AnswerIsStoredAsAnIpv6Address)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    LONGS_EQUAL(AF_INET6, Ipv6Result()->sin6_family);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AnIpv6AnswerTakesThePortArgument)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve(TEST_ALTERNATE_PORT);
    LONGS_EQUAL(TEST_ALTERNATE_PORT, ntohs(Ipv6Result()->sin6_port));
}

TEST(SolidSyslogPosixResolver, AnIpv6AnswerKeepsTheZoneItsLiteralNamed)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_ZONED_IPV6_ADDRESS);
    Resolve();
    LONGS_EQUAL(TEST_ZONE, Ipv6Result()->sin6_scope_id);
}

TEST(SolidSyslogPosixResolver, AnIpv4AnswerIsTakenWhenItIsAnsweredFirst)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AnIpv6AnswerIsTakenWhenItIsAnsweredFirst)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, TheFirstOfSeveralIpv4AnswersIsTaken)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    SocketFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV4_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, TheFirstOfSeveralIpv6AnswersIsTaken)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    SocketFake_AddGetAddrInfoAnswer(TEST_SECOND_IPV6_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, TheSecondAnswerIsTakenAtPositionOne)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    ResolveAt(1U);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, APositionPastTheLastAnswerWrapsToTheFirst)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    ResolveAt(2U);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AHostWithOneAddressGivesItAtEveryPosition)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    ResolveAt(1U);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AnAnswerInNeitherFamilyTakesNoPosition)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    SocketFake_AddGetAddrInfoAnswerOfFamily(AF_UNIX);
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    ResolveAt(1U);
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AnAnswerInNeitherFamilyIsNotCountedInTheWrap)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV4_ADDRESS);
    SocketFake_AddGetAddrInfoAnswerOfFamily(AF_UNIX);
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    ResolveAt(2U);
    STRCMP_EQUAL(TEST_IPV4_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AnAnswerInNeitherFamilyIsPassedOverForOneThatFollows)
{
    SocketFake_AddGetAddrInfoAnswerOfFamily(AF_UNIX);
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    STRCMP_EQUAL(TEST_IPV6_ADDRESS, ResultAsString());
}

TEST(SolidSyslogPosixResolver, AnAnswerInNeitherFamilyDoesNotResolve)
{
    SocketFake_AddGetAddrInfoAnswerOfFamily(AF_UNIX);
    CHECK_FALSE(Resolve());
}

TEST(SolidSyslogPosixResolver, AnAnswerInNeitherFamilyIsReported)
{
    SocketFake_AddGetAddrInfoAnswerOfFamily(AF_UNIX);
    ErrorHandlerFake_Install(nullptr);

    Resolve();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogPosixResolverErrorSource,
        SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
        SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
    );
}

TEST(SolidSyslogPosixResolver, AnAnswerInNeitherFamilyLeavesTheAddressUnwritten)
{
    SocketFake_AddGetAddrInfoAnswerOfFamily(AF_UNIX);
    Resolve();
    struct sockaddr_in6 zeroes = {};
    MEMCMP_EQUAL(&zeroes, Ipv6Result(), sizeof(zeroes));
}

TEST(SolidSyslogPosixResolver, AnAnswerInNeitherFamilyIsStillFreed)
{
    SocketFake_AddGetAddrInfoAnswerOfFamily(AF_UNIX);
    Resolve();
    CALLED_FAKE(SocketFake_FreeAddrInfo, ONCE);
}

TEST(SolidSyslogPosixResolver, ReturnsFalseWhenGetAddrInfoFails)
{
    SocketFake_SetGetAddrInfoFails(true);
    CHECK_FALSE(Resolve());
}

TEST(SolidSyslogPosixResolver, AFailedLookupIsNotReportedByTheResolver)
{
    SocketFake_SetGetAddrInfoFails(true);
    ErrorHandlerFake_Install(nullptr);

    Resolve();

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogPosixResolver, DoesNotFreeAddrInfoWhenGetAddrInfoFails)
{
    SocketFake_SetGetAddrInfoFails(true);
    Resolve();
    CALLED_FAKE(SocketFake_FreeAddrInfo, NEVER);
}

TEST(SolidSyslogPosixResolver, FreesAddrInfoOnSuccess)
{
    SocketFake_AddGetAddrInfoAnswer(TEST_IPV6_ADDRESS);
    Resolve();
    CALLED_FAKE(SocketFake_FreeAddrInfo, ONCE);
}

TEST(SolidSyslogPosixResolver, TheErrorSourceNamesItsDetailsThroughResolverErrors)
{
    CHECK(SolidSyslogResolverErrors_Name == SolidSyslogPosixResolverErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogPosixResolverPool)
{
    struct SolidSyslogResolver* pooled[SOLIDSYSLOG_RESOLVER_POOL_SIZE] = {};
    struct SolidSyslogResolver* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogPosixResolver_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogPosixResolver_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogPosixResolver_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogPosixResolverPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogPosixResolver_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogPosixResolverPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogPosixResolver_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogPosixResolverErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogPosixResolverPool, FallbackResolveReturnsFalse)
{
    FillPool();
    overflow = SolidSyslogPosixResolver_Create();

    struct SolidSyslogAddress* fallbackResult = SolidSyslogPosixAddress_Create();
    CHECK_FALSE(
        SolidSyslogResolver_Resolve(overflow, SOLIDSYSLOG_TRANSPORT_UDP, TEST_HOST, TEST_PORT, 0U, fallbackResult)
    );
    SolidSyslogPosixAddress_Destroy(fallbackResult);
}

TEST(SolidSyslogPosixResolverPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogPosixResolver_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogPosixResolverPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogPosixResolver_Create();

    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogPosixResolverPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogPosixResolver_Create();
    ConfigLockFake_Install();

    SolidSyslogPosixResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogPosixResolverPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogResolver stranger = {};

    SolidSyslogPosixResolver_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogPosixResolverPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogResolver stranger = {};

    SolidSyslogPosixResolver_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogPosixResolverPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogPosixResolver_Create();
    SolidSyslogPosixResolver_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogPosixResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}
