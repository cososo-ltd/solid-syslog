#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cstdint>
#include <string>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "LwipFakeMarshalGuard.h"
#include "LwipNetifFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipRawAddress.h"
#include "SolidSyslogLwipRawAddressPrivate.h"
#include "SolidSyslogLwipRawMarshal.h"
#include "SolidSyslogLwipRawResolver.h"
#include "SolidSyslogLwipRawResolverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolver.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogResolverErrors.h"
#include "SolidSyslogError.h"
#include "lwip/ip_addr.h"

// Asserts the most recent ErrorHandlerFake call matched (severity, source, code).
// Use after the act-phase of a test that expects exactly one SolidSyslog_Error call.
#define CHECK_REPORTED(severity, source, expectedCategory, code) \
    CHECK_ERROR_REPORTED_ONCE((severity), &(source), (expectedCategory), (code))

// clang-format off
static const char* const TEST_HOST               = "127.0.0.1";
static const uint16_t    TEST_PORT               = 514;
static const char* const TEST_IPV6_ADDRESS       = "2001:db8::1";
static const char* const TEST_IPV6_ADDRESS_AS_LWIP_PRINTS_IT = "2001:DB8::1";
static const char* const TEST_INTERFACE          = "en0";
static const uint8_t     TEST_INTERFACE_INDEX    = 3;
static const char* const TEST_ZONED_IPV6_ADDRESS = "fe80::1%en0";
static const char* const TEST_IPV6_ADDRESS_WITH_AN_EMPTY_ZONE = "fe80::1%";
static const char* const TEST_IPV6_ADDRESS_WITH_A_ONE_CHARACTER_ZONE = "fe80::1%e";
// clang-format on

// clang-format off
TEST_GROUP(SolidSyslogLwipRawResolver)
{
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogAddress*  addr     = nullptr;

    void setup() override
    {
        LwipNetifFake_Reset();
        LwipFakeMarshalGuard_Reset();
        SolidSyslogLwipRaw_SetMarshal(LwipFakeMarshalGuard_TrackingMarshal);
        resolver = SolidSyslogLwipRawResolver_Create();
        addr     = SolidSyslogLwipRawAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogLwipRawAddress_Destroy(addr);
        SolidSyslogLwipRawResolver_Destroy(resolver);
        SolidSyslogLwipRaw_SetMarshal(nullptr);
        LwipFakeMarshalGuard_CheckNoBreach();
    }

    bool Resolve(const char* host = TEST_HOST, uint16_t port = TEST_PORT, enum SolidSyslogTransport transport = SOLIDSYSLOG_TRANSPORT_UDP) const
    {
        return SolidSyslogResolver_Resolve(resolver, transport, host, port, SOLIDSYSLOG_ADDRESS_CHOICE_FIRST, addr);
    }
};

// clang-format on

TEST(SolidSyslogLwipRawResolver, CreateSucceeds)

{
    CHECK(resolver != nullptr);
}

TEST(SolidSyslogLwipRawResolver, ResolveReturnsTrueOnLiteralIpv4)

{
    CHECK_TRUE(Resolve());
}

TEST(SolidSyslogLwipRawResolver, ResolvePopulatesIpFromLiteralIpv4)

{
    Resolve("127.0.0.1");

    STRCMP_EQUAL("127.0.0.1", ipaddr_ntoa(&SolidSyslogLwipRawAddress_AsConst(addr)->Ip));
}

TEST(SolidSyslogLwipRawResolver, ResolvePopulatesPortFromArg)

{
    Resolve(TEST_HOST, 9999);

    LONGS_EQUAL(9999, SolidSyslogLwipRawAddress_AsConst(addr)->Port);
}

TEST(SolidSyslogLwipRawResolver, ResolveReturnsFalseOnNonLiteralHost)

{
    // Locks in the no-DNS contract: a hostname that isn't a literal dotted-quad
    // is rejected. Real DNS would land as the future SolidSyslogLwipRawDnsResolver
    // sibling (S28.07), not as a flag on this class.
    CHECK_FALSE(Resolve("example.com"));
}

TEST(SolidSyslogLwipRawResolver, ResolveReturnsFalseWhenIpaddrAtonRejectsHost)

{
    // We defer to lwIP's ipaddr_aton - whatever the parser accepts, we accept;
    // whatever it rejects, we reject. We do not enforce any specific shape on
    // top of the parser (no dotted-quad-only check) so the tests assert only
    // the rejection contract for clearly non-numeric inputs (DNS names,
    // alphabetic, empty), not a specific accept-list.
    CHECK_FALSE(Resolve("a.b.c.d"));
    CHECK_FALSE(Resolve(""));
}

TEST(SolidSyslogLwipRawResolver, UdpTransportResolvesIdenticallyToTcp)

{
    // Locks in that the literal-IPv4 resolver does not dispatch on transport -
    // a future reader must not add transport-typed pcb selection here.
    Resolve(TEST_HOST, TEST_PORT, SOLIDSYSLOG_TRANSPORT_UDP);
    std::string udpIp = ipaddr_ntoa(&SolidSyslogLwipRawAddress_AsConst(addr)->Ip);
    uint16_t udpPort = SolidSyslogLwipRawAddress_AsConst(addr)->Port;

    Resolve(TEST_HOST, TEST_PORT, SOLIDSYSLOG_TRANSPORT_TCP);

    STRCMP_EQUAL(udpIp.c_str(), ipaddr_ntoa(&SolidSyslogLwipRawAddress_AsConst(addr)->Ip));
    LONGS_EQUAL(udpPort, SolidSyslogLwipRawAddress_AsConst(addr)->Port);
}

TEST(SolidSyslogLwipRawResolver, AnIpv6LiteralResolves)
{
    CHECK_TRUE(Resolve(TEST_IPV6_ADDRESS));
}

TEST(SolidSyslogLwipRawResolver, AnIpv6LiteralIsStoredAsAnIpv6Address)
{
    Resolve(TEST_IPV6_ADDRESS);

    CHECK_TRUE(IP_IS_V6(&SolidSyslogLwipRawAddress_AsConst(addr)->Ip));
}

TEST(SolidSyslogLwipRawResolver, AnIpv6LiteralIsStoredAsItsOwnAddress)
{
    Resolve(TEST_IPV6_ADDRESS);

    STRCMP_EQUAL(TEST_IPV6_ADDRESS_AS_LWIP_PRINTS_IT, ipaddr_ntoa(&SolidSyslogLwipRawAddress_AsConst(addr)->Ip));
}

TEST(SolidSyslogLwipRawResolver, AnIpv6LiteralTakesThePortArgument)
{
    Resolve(TEST_IPV6_ADDRESS, 9999);

    LONGS_EQUAL(9999, SolidSyslogLwipRawAddress_AsConst(addr)->Port);
}

TEST(SolidSyslogLwipRawResolver, AZonedLiteralKeepsTheIndexOfTheInterfaceItNames)
{
    LwipNetifFake_SetInterface(TEST_INTERFACE, TEST_INTERFACE_INDEX);

    Resolve(TEST_ZONED_IPV6_ADDRESS);

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access) -- lwIP keeps the zone inside its address union, and its own accessor is the only way to it
    LONGS_EQUAL(TEST_INTERFACE_INDEX, ip6_addr_zone(ip_2_ip6(&SolidSyslogLwipRawAddress_AsConst(addr)->Ip)));
}

TEST(SolidSyslogLwipRawResolver, AnInterfaceIsLookedUpOnTheThreadThatOwnsTheStack)
{
    LwipNetifFake_SetInterface(TEST_INTERFACE, TEST_INTERFACE_INDEX);

    Resolve(TEST_ZONED_IPV6_ADDRESS);

    LwipFakeMarshalGuard_CheckNoBreach();
}

TEST(SolidSyslogLwipRawResolver, AZonedLiteralThatNamesNoInterfaceDoesNotResolve)
{
    CHECK_FALSE(Resolve(TEST_ZONED_IPV6_ADDRESS));
}

TEST(SolidSyslogLwipRawResolver, AnEmptyZoneIsNotLookedUp)
{
    Resolve(TEST_IPV6_ADDRESS_WITH_AN_EMPTY_ZONE);

    LONGS_EQUAL(0, LwipNetifFake_NetifFindCallCount());
}

TEST(SolidSyslogLwipRawResolver, AZoneOfOneCharacterIsNotLookedUp)
{
    Resolve(TEST_IPV6_ADDRESS_WITH_A_ONE_CHARACTER_ZONE);

    LONGS_EQUAL(0, LwipNetifFake_NetifFindCallCount());
}

TEST(SolidSyslogLwipRawResolver, AZoneTooShortToNameAnInterfaceDoesNotResolve)
{
    CHECK_FALSE(Resolve(TEST_IPV6_ADDRESS_WITH_A_ONE_CHARACTER_ZONE));
}

TEST(SolidSyslogLwipRawResolver, TheErrorSourceNamesItsDetailsThroughResolverErrors)
{
    CHECK(SolidSyslogResolverErrors_Name == SolidSyslogLwipRawResolverErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogLwipRawResolverPool)
{
    struct SolidSyslogResolver* pooled[SOLIDSYSLOG_RESOLVER_POOL_SIZE] = {};
    struct SolidSyslogResolver* overflow                                         = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogLwipRawResolver_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogLwipRawResolver_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogLwipRawResolver_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogLwipRawResolverPool, FillingPoolThenOverflowReturnsDistinctFallback)

{
    FillPool();

    overflow = SolidSyslogLwipRawResolver_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogLwipRawResolverPool, ExhaustedCreateReportsError)

{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogLwipRawResolver_Create();

    CHECK_REPORTED(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        SolidSyslogLwipRawResolverErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogLwipRawResolverPool, FallbackResolveReturnsFalse)

{
    FillPool();
    overflow = SolidSyslogLwipRawResolver_Create();
    struct SolidSyslogAddress* fallbackResult = SolidSyslogLwipRawAddress_Create();

    CHECK_FALSE(SolidSyslogResolver_Resolve(
        overflow,
        SOLIDSYSLOG_TRANSPORT_UDP,
        TEST_HOST,
        TEST_PORT,
        SOLIDSYSLOG_ADDRESS_CHOICE_FIRST,
        fallbackResult
    ));

    SolidSyslogLwipRawAddress_Destroy(fallbackResult);
}

TEST(SolidSyslogLwipRawResolverPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)

{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogLwipRawResolver_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipRawResolverPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)

{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogLwipRawResolver_Create();

    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogLwipRawResolverPool, DestroyOfPooledHandleLocksOnce)

{
    pooled[0] = SolidSyslogLwipRawResolver_Create();
    ConfigLockFake_Install();

    SolidSyslogLwipRawResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipRawResolverPool, DestroyOfUnknownHandleDoesNotLock)

{
    ConfigLockFake_Install();
    struct SolidSyslogResolver stranger = {};

    SolidSyslogLwipRawResolver_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogLwipRawResolverPool, DestroyOfUnknownHandleReportsWarning)

{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogResolver stranger = {};

    SolidSyslogLwipRawResolver_Destroy(&stranger);

    CHECK_REPORTED(
        SOLIDSYSLOG_SEVERITY_WARNING,
        SolidSyslogLwipRawResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogLwipRawResolverPool, DestroyOfStaleHandleReportsWarning)

{
    pooled[0] = SolidSyslogLwipRawResolver_Create();
    SolidSyslogLwipRawResolver_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogLwipRawResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_REPORTED(
        SOLIDSYSLOG_SEVERITY_WARNING,
        SolidSyslogLwipRawResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}
