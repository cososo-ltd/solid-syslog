#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>

#include <cstdint>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "ZephyrNetIfFake.h"
#include "ZephyrSocketFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrResolver.h"
#include "SolidSyslogZephyrResolverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolver.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogResolverErrors.h"
#include "SolidSyslogError.h"

// clang-format off
// 6514 rather than 514: 514 is 0x0202, so host and network order are the same
// bytes and an assertion on the port would hold whichever the adapter wrote.
static const char* const TEST_HOST            = "collector.example.test";
static const char* const TEST_ALTERNATE_HOST  = "elsewhere.example.test";
static const uint32_t    TEST_IPV4_HOST_ORDER = 0xC000020AU;
static const uint32_t    TEST_OTHER_IPV4      = 0xC6336407U;
static const uint8_t     TEST_IPV6[16]        = {0x20, 0x01, 0x0D, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x0A};
static const uint8_t     TEST_OTHER_IPV6[16]  = {0x20, 0x01, 0x0D, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x0B};
static const uint8_t     TEST_NO_SCOPE        = 0U;
static const uint8_t     TEST_SCOPE           = 3U;
static const uint8_t     TEST_OTHER_SCOPE     = 4U;
static const uint16_t    TEST_PORT            = 6514U;
static const uint16_t    TEST_ALTERNATE_PORT  = 9999U;
static const int         TEST_OTHER_FAMILY    = NET_AF_INET6 + 1;
// clang-format on

// clang-format off
TEST_GROUP(SolidSyslogZephyrResolver)
{
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogAddress*  result   = nullptr;

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrNetIfFake_Reset();
        resolver = SolidSyslogZephyrResolver_Create();
        result   = SolidSyslogZephyrAddress_Create();
        // Installed after the pool draws above, so an event count starts clean.
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogZephyrAddress_Destroy(result);
        SolidSyslogZephyrResolver_Destroy(resolver);
    }

    bool Resolve(const char* host, uint16_t port, enum SolidSyslogTransport transport = SOLIDSYSLOG_TRANSPORT_UDP) const
    {
        return SolidSyslogResolver_Resolve(resolver, transport, host, port, SOLIDSYSLOG_ADDRESS_CHOICE_FIRST, result);
    }

    // The host's first address, which leaves the result holding it.
    void ResolveFirst() const
    {
        Resolve(TEST_HOST, TEST_PORT, SOLIDSYSLOG_TRANSPORT_TCP);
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
    const struct net_sockaddr_in* Result() const
    {
        return net_sin(SolidSyslogZephyrAddress_AsConstSockaddr(result));
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    const struct net_sockaddr_in6* Result6() const
    {
        return SolidSyslogZephyrAddress_AsConstSockaddrIn6(result);
    }
};

// clang-format on

#define CHECK_IPV6_STORED(expected) MEMCMP_EQUAL((expected), Result6()->sin6_addr.s6_addr, sizeof(expected))

TEST(SolidSyslogZephyrResolver, ResolveWritesTheResolvedIpv4Endpoint)
{
    ZephyrSocketFake_SetLookupResult(TEST_IPV4_HOST_ORDER);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_INET, Result()->sin_family);
    LONGS_EQUAL(net_htons(TEST_PORT), Result()->sin_port);
    LONGS_EQUAL(net_htonl(TEST_IPV4_HOST_ORDER), Result()->sin_addr.s_addr);
}

TEST(SolidSyslogZephyrResolver, TheHostIsFirstReadAsAnAddressInEitherFamily)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(ZSOCK_AI_NUMERICHOST, ZephyrSocketFake_HintsFlagsOfCall(0U));
    LONGS_EQUAL(NET_AF_UNSPEC, ZephyrSocketFake_HintsFamilyOfCall(0U));
}

TEST(SolidSyslogZephyrResolver, AnAddressGivenAsTheHostIsNotLookedUpAsAName)
{
    ZephyrSocketFake_SetNumericHostReturn(0);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(1U, ZephyrSocketFake_GetAddrInfoCallCount());
}

TEST(SolidSyslogZephyrResolver, ANameIsThenAskedForWithNoServiceName)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(2U, ZephyrSocketFake_GetAddrInfoCallCount());
    LONGS_EQUAL(0, ZephyrSocketFake_HintsFlagsOfCall(1U));
    STRCMP_EQUAL(TEST_HOST, ZephyrSocketFake_LastHost());
    POINTERS_EQUAL(nullptr, ZephyrSocketFake_LastService());
}

TEST(SolidSyslogZephyrResolver, ANameIsAskedForInEitherFamilyOnADeviceWithNoAddress)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_UNSPEC, ZephyrSocketFake_HintsFamilyOfCall(1U));
}

TEST(SolidSyslogZephyrResolver, ANameIsAskedForAsIpv4OnADeviceWithOnlyAnIpv4Address)
{
    ZephyrNetIfFake_AddInterface(true, false);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_INET, ZephyrSocketFake_HintsFamilyOfCall(1U));
}

TEST(SolidSyslogZephyrResolver, ANameIsAskedForAsIpv6OnADeviceWithOnlyAnIpv6Address)
{
    ZephyrNetIfFake_AddInterface(false, true);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_INET6, ZephyrSocketFake_HintsFamilyOfCall(1U));
}

TEST(SolidSyslogZephyrResolver, ANameIsAskedForInEitherFamilyOnADeviceWithAnAddressInBoth)
{
    ZephyrNetIfFake_AddInterface(true, true);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_UNSPEC, ZephyrSocketFake_HintsFamilyOfCall(1U));
}

TEST(SolidSyslogZephyrResolver, AnIpv4AddressOnALaterInterfaceCounts)
{
    ZephyrNetIfFake_AddInterface(false, false);
    ZephyrNetIfFake_AddInterface(true, false);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_INET, ZephyrSocketFake_HintsFamilyOfCall(1U));
}

TEST(SolidSyslogZephyrResolver, AnIpv6AddressOnALaterInterfaceCounts)
{
    ZephyrNetIfFake_AddInterface(false, false);
    ZephyrNetIfFake_AddInterface(false, true);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_INET6, ZephyrSocketFake_HintsFamilyOfCall(1U));
}

TEST(SolidSyslogZephyrResolver, ResolveForUdpAsksForADatagramSocket)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT, SOLIDSYSLOG_TRANSPORT_UDP));

    LONGS_EQUAL(NET_SOCK_DGRAM, ZephyrSocketFake_LastHintsSocketType());
}

TEST(SolidSyslogZephyrResolver, ResolveForTcpAsksForAStreamSocket)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT, SOLIDSYSLOG_TRANSPORT_TCP));

    LONGS_EQUAL(NET_SOCK_STREAM, ZephyrSocketFake_LastHintsSocketType());
}

TEST(SolidSyslogZephyrResolver, ResolveFreesTheAnswerItWasGiven)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(1U, ZephyrSocketFake_FreeAddrInfoCallCount());
}

TEST(SolidSyslogZephyrResolver, AnIpv6AnswerResolves)
{
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));
}

TEST(SolidSyslogZephyrResolver, AnIpv6AnswerIsStoredAsAnIpv6Address)
{
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_INET6, Result6()->sin6_family);
    CHECK_IPV6_STORED(TEST_IPV6);
}

TEST(SolidSyslogZephyrResolver, AnIpv6AnswerTakesThePortArgument)
{
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(net_htons(TEST_PORT), Result6()->sin6_port);
}

TEST(SolidSyslogZephyrResolver, AnIpv6AnswerKeepsTheScopeItCameWith)
{
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(TEST_SCOPE, Result6()->sin6_scope_id);
}

TEST(SolidSyslogZephyrResolver, AnIpv4AnswerIsTakenWhenItIsAnsweredFirst)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_INET, Result()->sin_family);
    LONGS_EQUAL(net_htonl(TEST_IPV4_HOST_ORDER), Result()->sin_addr.s_addr);
}

TEST(SolidSyslogZephyrResolver, AnIpv6AnswerIsTakenWhenItIsAnsweredFirst)
{
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_IPV6_STORED(TEST_IPV6);
}

TEST(SolidSyslogZephyrResolver, TheFirstOfSeveralIpv4AnswersIsTaken)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_OTHER_IPV4);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(net_htonl(TEST_IPV4_HOST_ORDER), Result()->sin_addr.s_addr);
}

TEST(SolidSyslogZephyrResolver, TheFirstOfSeveralIpv6AnswersIsTaken)
{
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_OTHER_IPV6, TEST_NO_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_IPV6_STORED(TEST_IPV6);
}

TEST(SolidSyslogZephyrResolver, AFailedLookupIsRefusedWithoutAnEvent)
{
    ZephyrSocketFake_SetLookupReturn(DNS_EAI_FAIL);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
    LONGS_EQUAL(0U, ZephyrSocketFake_FreeAddrInfoCallCount());
}

TEST(SolidSyslogZephyrResolver, AFailedLookupLeavesTheCallersAddressAlone)
{
    ZephyrSocketFake_SetLookupResult(TEST_IPV4_HOST_ORDER);
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));
    ZephyrSocketFake_SetLookupReturn(DNS_EAI_FAIL);

    CHECK_FALSE(Resolve(TEST_ALTERNATE_HOST, TEST_ALTERNATE_PORT));

    LONGS_EQUAL(net_htons(TEST_PORT), Result()->sin_port);
    LONGS_EQUAL(net_htonl(TEST_IPV4_HOST_ORDER), Result()->sin_addr.s_addr);
}

TEST(SolidSyslogZephyrResolver, TheNextAddressIsTheOneAfterTheOneHeld)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);
    ResolveFirst();

    ResolveNext();

    CHECK_IPV6_STORED(TEST_IPV6);
}

TEST(SolidSyslogZephyrResolver, TheNextAddressFollowsTheOneHeldWhereverTheLookupNowGivesIt)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_OTHER_IPV6, TEST_NO_SCOPE);
    ResolveFirst();
    ZephyrSocketFake_ForgetLookupAnswers();
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_OTHER_IPV6, TEST_NO_SCOPE);
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);

    ResolveNext();

    CHECK_IPV6_STORED(TEST_IPV6);
}

TEST(SolidSyslogZephyrResolver, TheNextAddressAfterTheLastIsTheFirst)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);
    ResolveFirst();
    ResolveNext();

    ResolveNext();

    LONGS_EQUAL(net_htonl(TEST_IPV4_HOST_ORDER), Result()->sin_addr.s_addr);
}

TEST(SolidSyslogZephyrResolver, TheNextAddressPassesOverAnAnswerThatRepeatsTheOneHeld)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_OTHER_IPV4);
    ResolveFirst();

    ResolveNext();

    LONGS_EQUAL(net_htonl(TEST_OTHER_IPV4), Result()->sin_addr.s_addr);
}

TEST(SolidSyslogZephyrResolver, TheNextAddressOfAHostWithOneIsThatOne)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ResolveFirst();

    CHECK_TRUE(ResolveChoosing(SOLIDSYSLOG_ADDRESS_CHOICE_NEXT));
}

TEST(SolidSyslogZephyrResolver, TheNextAddressIsTheFirstWhereTheHostNoLongerHasTheOneHeld)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ResolveFirst();
    ZephyrSocketFake_ForgetLookupAnswers();
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_OTHER_IPV6, TEST_NO_SCOPE);

    ResolveNext();

    CHECK_IPV6_STORED(TEST_IPV6);
}

TEST(SolidSyslogZephyrResolver, TwoIpv4AddressesAreToldApart)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_OTHER_IPV4);
    ResolveFirst();
    ResolveNext();

    ResolveNext();

    LONGS_EQUAL(net_htonl(TEST_IPV4_HOST_ORDER), Result()->sin_addr.s_addr);
}

TEST(SolidSyslogZephyrResolver, TwoIpv6AddressesAreToldApart)
{
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_OTHER_IPV6, TEST_NO_SCOPE);
    ResolveFirst();
    ResolveNext();

    ResolveNext();

    CHECK_IPV6_STORED(TEST_IPV6);
}

TEST(SolidSyslogZephyrResolver, OneIpv6AddressInTwoZonesIsToldApart)
{
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_SCOPE);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_OTHER_SCOPE);
    ResolveFirst();
    ResolveNext();

    ResolveNext();

    LONGS_EQUAL(TEST_SCOPE, Result6()->sin6_scope_id);
}

TEST(SolidSyslogZephyrResolver, TheSameAddressIsTheOneHeldWhereTheHostStillHasIt)
{
    ZephyrSocketFake_AddLookupIpv4Answer(TEST_IPV4_HOST_ORDER);
    ZephyrSocketFake_AddLookupIpv6Answer(TEST_IPV6, TEST_NO_SCOPE);
    ResolveFirst();
    ResolveNext();

    ResolveSame();

    CHECK_IPV6_STORED(TEST_IPV6);
}

TEST(SolidSyslogZephyrResolver, AnAnswerInNeitherFamilyIsNotTakenForTheAddressHeld)
{
    ZephyrSocketFake_SetLookupFamily(NET_AF_UNSPEC);

    CHECK_FALSE(ResolveChoosing(SOLIDSYSLOG_ADDRESS_CHOICE_SAME));
}

TEST(SolidSyslogZephyrResolver, AnAnswerInNeitherFamilyIsRefusedAndReported)
{
    ZephyrSocketFake_SetLookupFamily(TEST_OTHER_FAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrResolverErrorSource,
        SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
        SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
    );
}

TEST(SolidSyslogZephyrResolver, AnAnswerInNeitherFamilyIsStillFreed)
{
    ZephyrSocketFake_SetLookupFamily(TEST_OTHER_FAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(1U, ZephyrSocketFake_FreeAddrInfoCallCount());
}

TEST(SolidSyslogZephyrResolver, AnAnswerInNeitherFamilyLeavesTheCallersAddressAlone)
{
    ZephyrSocketFake_SetLookupFamily(TEST_OTHER_FAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(0U, Result()->sin_port);
    LONGS_EQUAL(0U, Result()->sin_addr.s_addr);
}

TEST(SolidSyslogZephyrResolver, AStackThatServesNeitherFamilyIsReported)
{
    ZephyrSocketFake_SetLookupReturn(DNS_EAI_ADDRFAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrResolverErrorSource,
        SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
        SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
    );
}

TEST(SolidSyslogZephyrResolver, AStackThatServesNeitherFamilyFreesNothing)
{
    ZephyrSocketFake_SetLookupReturn(DNS_EAI_ADDRFAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(0U, ZephyrSocketFake_FreeAddrInfoCallCount());
}

// Zephyr has two codes for a family it will not serve: its DNS resolver
// answers this one, and its socket layer the one above.
TEST(SolidSyslogZephyrResolver, AResolverThatServesNeitherFamilyIsReported)
{
    ZephyrSocketFake_SetLookupReturn(DNS_EAI_FAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrResolverErrorSource,
        SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
        SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
    );
}

TEST(SolidSyslogZephyrResolver, TheErrorSourceNamesItsDetailsThroughResolverErrors)
{
    CHECK(SolidSyslogResolverErrors_Name == SolidSyslogZephyrResolverErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrResolverPool)
{
    struct SolidSyslogResolver* pooled[SOLIDSYSLOG_RESOLVER_POOL_SIZE] = {};
    struct SolidSyslogResolver* overflow                               = nullptr;
    struct SolidSyslogAddress*  address                                = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrResolver_Destroy(handle);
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
            slot = SolidSyslogZephyrResolver_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrResolverPool, FillingPoolThenOverflowReturnsTheNullResolver)
{
    FillPool();

    overflow = SolidSyslogZephyrResolver_Create();

    POINTERS_EQUAL(SolidSyslogNullResolver_Get(), overflow);
}

TEST(SolidSyslogZephyrResolverPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrResolver_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrResolverErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrResolverPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrResolver_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrResolverPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogZephyrResolver_Create();

    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogZephyrResolverPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogZephyrResolver_Create();
    ConfigLockFake_Install();

    SolidSyslogZephyrResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrResolverPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogZephyrResolver_Destroy(reinterpret_cast<struct SolidSyslogResolver*>(&stranger));

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrResolverPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogZephyrResolver_Destroy(reinterpret_cast<struct SolidSyslogResolver*>(&stranger));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrResolverPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogZephyrResolver_Create();
    SolidSyslogZephyrResolver_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrResolverPool, ResolvingAfterDestroyIsASafeNoOp)
{
    struct SolidSyslogResolver* stale = SolidSyslogZephyrResolver_Create();
    address = SolidSyslogZephyrAddress_Create();
    SolidSyslogZephyrResolver_Destroy(stale);
    ZephyrSocketFake_Reset();

    bool resolved = SolidSyslogResolver_Resolve(
        stale,
        SOLIDSYSLOG_TRANSPORT_UDP,
        TEST_HOST,
        TEST_PORT,
        SOLIDSYSLOG_ADDRESS_CHOICE_FIRST,
        address
    );

    CHECK_FALSE(resolved);
    LONGS_EQUAL(0U, ZephyrSocketFake_GetAddrInfoCallCount());
}
