#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "lwip/ip6_addr.h"
#include "lwip/sockets.h"

#include <cstdint>
#include <cstring>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "LwipNetdbFake.h"
#include "LwipNetifFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogLwipSocketAddress.h"
#include "SolidSyslogLwipSocketAddressPrivate.h"
#include "SolidSyslogLwipSocketDualStackResolver.h"
#include "SolidSyslogLwipSocketDualStackResolverErrors.h"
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
static const char* const TEST_IPV4            = "192.0.2.10";
static const uint32_t    TEST_IPV4_HOST_ORDER = 0xC000020AU;
// 2001:db8::1, in the documentation prefix.
static const uint8_t     TEST_IPV6_BYTES[16]  = {0x20U, 0x01U, 0x0DU, 0xB8U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0x01U};
// The device's own addresses: fe80::20 is link-local and ::1 the loopback.
static const char* const TEST_OWN_IPV4        = "192.0.2.20";
static const char* const TEST_LOOPBACK_IPV4   = "127.0.0.1";
static const uint8_t     TEST_OWN_IPV6[16]    = {0x20U, 0x01U, 0x0DU, 0xB8U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0x20U};
static const uint8_t     TEST_LINK_LOCAL[16]  = {0xFEU, 0x80U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0x20U};
static const uint8_t     TEST_LOOPBACK_IPV6[16] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0x01U};
static const uint32_t    TEST_SCOPE           = 3U;
static const uint32_t    TEST_NO_SCOPE        = 0U;
static const int         TEST_OTHER_FAMILY    = 99;
static const uint16_t    TEST_PORT            = 6514U;
static const uint16_t    TEST_ALTERNATE_PORT  = 9999U;
// clang-format on

// The first lookup reads the host as an address; the second asks for the name.
#define CHECK_NAME_ASKED_FOR_IN(family) LONGS_EQUAL((family), LwipNetdbFake_HintsFamilyOfCall(1U))

// clang-format off
TEST_GROUP(SolidSyslogLwipSocketDualStackResolver)
{
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogAddress*  result   = nullptr;

    void setup() override
    {
        LwipNetdbFake_Reset();
        LwipNetifFake_Reset();
        resolver = SolidSyslogLwipSocketDualStackResolver_Create();
        result   = SolidSyslogLwipSocketAddress_Create();
        // Installed after the pool draws above, so an event count starts clean.
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogLwipSocketAddress_Destroy(result);
        SolidSyslogLwipSocketDualStackResolver_Destroy(resolver);
    }

    bool Resolve(const char* host, uint16_t port, enum SolidSyslogTransport transport = SOLIDSYSLOG_TRANSPORT_UDP) const
    {
        return SolidSyslogResolver_Resolve(resolver, transport, host, port, SOLIDSYSLOG_ADDRESS_CHOICE_FIRST, result);
    }

    // Against the address the result holds, as a sender asks after it has resolved once.
    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of how the name was asked for resolves for that alone
    bool ResolveNext(const char* host = TEST_HOST) const
    {
        return ResolveChoosing(SOLIDSYSLOG_ADDRESS_CHOICE_NEXT, host);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of how the name was asked for resolves for that alone
    bool ResolveSame(const char* host = TEST_HOST) const
    {
        return ResolveChoosing(SOLIDSYSLOG_ADDRESS_CHOICE_SAME, host);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- a test of how the name was asked for resolves for that alone
    bool ResolveChoosing(enum SolidSyslogAddressChoice choice, const char* host) const
    {
        return SolidSyslogResolver_Resolve(resolver, SOLIDSYSLOG_TRANSPORT_TCP, host, TEST_PORT, choice, result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    struct sockaddr_in Ipv4Result() const
    {
        struct sockaddr_in value = {};
        memcpy(&value, SolidSyslogLwipSocketAddress_AsConstSockaddr(result), sizeof(value));
        return value;
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    struct sockaddr_in6 Ipv6Result() const
    {
        struct sockaddr_in6 value = {};
        memcpy(&value, SolidSyslogLwipSocketAddress_AsConstSockaddr(result), sizeof(value));
        return value;
    }
};

// clang-format on

TEST(SolidSyslogLwipSocketDualStackResolver, CreateReturnsNonNull)
{
    CHECK(resolver != nullptr);
}

TEST(SolidSyslogLwipSocketDualStackResolver, TheHostIsFirstReadAsAnAddressInEitherFamily)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(AI_NUMERICHOST, LwipNetdbFake_HintsFlagsOfCall(0U));
    LONGS_EQUAL(AF_UNSPEC, LwipNetdbFake_HintsFamilyOfCall(0U));
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnAddressGivenAsTheHostIsNotLookedUpAsAName)
{
    LwipNetdbFake_SetNumericHostReturn(0);

    CHECK_TRUE(Resolve(TEST_IPV4, TEST_PORT));

    LONGS_EQUAL(1U, LwipNetdbFake_GetAddrInfoCallCount());
}

TEST(SolidSyslogLwipSocketDualStackResolver, ANameIsAskedForInEitherFamilyWithNoServiceName)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(2U, LwipNetdbFake_GetAddrInfoCallCount());
    STRCMP_EQUAL(TEST_HOST, LwipNetdbFake_LastNodename());
    POINTERS_EQUAL(nullptr, LwipNetdbFake_LastServname());
    LONGS_EQUAL(0, LwipNetdbFake_HintsFlagsOfCall(1U));
    CHECK_NAME_ASKED_FOR_IN(AF_UNSPEC);
}

TEST(SolidSyslogLwipSocketDualStackResolver, ANameIsAskedForAsIpv4OnADeviceWithOnlyAnIpv4Address)
{
    LwipNetifFake_AddIpv4Interface(TEST_OWN_IPV4);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_NAME_ASKED_FOR_IN(AF_INET);
}

TEST(SolidSyslogLwipSocketDualStackResolver, ANameIsAskedForAsIpv6OnADeviceWithOnlyAnIpv6Address)
{
    LwipNetifFake_AddIpv6Interface(TEST_OWN_IPV6, IP6_ADDR_PREFERRED);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_NAME_ASKED_FOR_IN(AF_INET6);
}

TEST(SolidSyslogLwipSocketDualStackResolver, ANameIsAskedForInEitherFamilyOnADeviceWithAnAddressInBoth)
{
    LwipNetifFake_AddIpv4Interface(TEST_OWN_IPV4);
    LwipNetifFake_AddIpv6Interface(TEST_OWN_IPV6, IP6_ADDR_PREFERRED);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_NAME_ASKED_FOR_IN(AF_UNSPEC);
}

TEST(SolidSyslogLwipSocketDualStackResolver, ALinkLocalAddressIsNotAnIpv6AddressToAskFor)
{
    LwipNetifFake_AddIpv4Interface(TEST_OWN_IPV4);
    LwipNetifFake_AddIpv6Interface(TEST_LINK_LOCAL, IP6_ADDR_PREFERRED);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_NAME_ASKED_FOR_IN(AF_INET);
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnIpv6AddressNotYetValidIsNotOneToAskFor)
{
    LwipNetifFake_AddIpv4Interface(TEST_OWN_IPV4);
    LwipNetifFake_AddIpv6Interface(TEST_OWN_IPV6, IP6_ADDR_TENTATIVE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_NAME_ASKED_FOR_IN(AF_INET);
}

TEST(SolidSyslogLwipSocketDualStackResolver, TheIpv6LoopbackIsNotAnAddressToAskFor)
{
    LwipNetifFake_AddIpv4Interface(TEST_OWN_IPV4);
    LwipNetifFake_AddIpv6Interface(TEST_LOOPBACK_IPV6, IP6_ADDR_PREFERRED);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_NAME_ASKED_FOR_IN(AF_INET);
}

TEST(SolidSyslogLwipSocketDualStackResolver, TheIpv4LoopbackIsNotAnAddressToAskFor)
{
    LwipNetifFake_AddIpv4Interface(TEST_LOOPBACK_IPV4);
    LwipNetifFake_AddIpv6Interface(TEST_OWN_IPV6, IP6_ADDR_PREFERRED);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_NAME_ASKED_FOR_IN(AF_INET6);
}

TEST(SolidSyslogLwipSocketDualStackResolver, TheNextAddressAfterAnIpv4OneIsAskedForAsIpv6)
{
    Resolve(TEST_HOST, TEST_PORT);

    ResolveNext();

    LONGS_EQUAL(AF_INET6, LwipNetdbFake_LastHintsFamily());
}

TEST(SolidSyslogLwipSocketDualStackResolver, TheNextAddressAfterAnIpv6OneIsAskedForAsIpv4)
{
    LwipNetdbFake_SetResultFamily(AF_INET6);
    Resolve(TEST_HOST, TEST_PORT);

    ResolveNext();

    LONGS_EQUAL(AF_INET, LwipNetdbFake_LastHintsFamily());
}

TEST(SolidSyslogLwipSocketDualStackResolver, ANameWithNoAddressInTheFamilyAskedForAloneIsAskedForInTheStacksOwnOrder)
{
    LwipNetdbFake_SetFamilyWithNoAddress(AF_INET6);
    Resolve(TEST_HOST, TEST_PORT);

    CHECK_TRUE(ResolveNext());

    LONGS_EQUAL(AF_UNSPEC, LwipNetdbFake_LastHintsFamily());
}

TEST(SolidSyslogLwipSocketDualStackResolver, TheSameAddressIsAskedForInItsOwnFamily)
{
    LwipNetdbFake_SetResultFamily(AF_INET6);
    Resolve(TEST_HOST, TEST_PORT);

    ResolveSame();

    LONGS_EQUAL(AF_INET6, LwipNetdbFake_LastHintsFamily());
}

TEST(SolidSyslogLwipSocketDualStackResolver, ADeviceWithAnAddressInOneFamilyAsksForItWhateverTheChoice)
{
    LwipNetifFake_AddIpv4Interface(TEST_OWN_IPV4);
    Resolve(TEST_HOST, TEST_PORT);

    ResolveNext();

    LONGS_EQUAL(AF_INET, LwipNetdbFake_LastHintsFamily());
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnAddressGivenAsTheHostIsItselfWhateverTheChoice)
{
    LwipNetdbFake_SetNumericHostReturn(0);
    Resolve(TEST_IPV4, TEST_PORT);

    CHECK_TRUE(ResolveNext(TEST_IPV4));

    LONGS_EQUAL(2U, LwipNetdbFake_GetAddrInfoCallCount());
}

TEST(SolidSyslogLwipSocketDualStackResolver, TheInterfacesAreReadUnderTheCoreLock)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(1U, LwipNetifFake_CoreLockCount());
    LONGS_EQUAL(1U, LwipNetifFake_CoreUnlockCount());
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnAddressGivenAsTheHostReadsNoInterface)
{
    LwipNetdbFake_SetNumericHostReturn(0);

    CHECK_TRUE(Resolve(TEST_IPV4, TEST_PORT));

    LONGS_EQUAL(0U, LwipNetifFake_CoreLockCount());
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnIpv4AnswerIsWrittenAsAnIpv4Endpoint)
{
    LwipNetdbFake_SetIpv4Result(TEST_IPV4);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(AF_INET, Ipv4Result().sin_family);
    LONGS_EQUAL(lwip_htons(TEST_PORT), Ipv4Result().sin_port);
    LONGS_EQUAL(lwip_htonl(TEST_IPV4_HOST_ORDER), Ipv4Result().sin_addr.s_addr);
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnIpv6AnswerIsWrittenAsAnIpv6Address)
{
    LwipNetdbFake_SetIpv6Result(TEST_IPV6_BYTES, TEST_NO_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(AF_INET6, Ipv6Result().sin6_family);
    struct sockaddr_in6 stored = Ipv6Result();
    MEMCMP_EQUAL(TEST_IPV6_BYTES, &stored.sin6_addr, sizeof(TEST_IPV6_BYTES));
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnIpv6AnswerCarriesTheCallersPort)
{
    LwipNetdbFake_SetIpv6Result(TEST_IPV6_BYTES, TEST_NO_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(lwip_htons(TEST_PORT), Ipv6Result().sin6_port);
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnIpv6AnswerKeepsTheZoneItsLiteralNamed)
{
    LwipNetdbFake_SetIpv6Result(TEST_IPV6_BYTES, TEST_SCOPE);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(TEST_SCOPE, Ipv6Result().sin6_scope_id);
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnIpv4AnswerReplacesAnIpv6OneHeldBefore)
{
    LwipNetdbFake_SetIpv6Result(TEST_IPV6_BYTES, TEST_SCOPE);
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));
    LwipNetdbFake_Reset();
    LwipNetdbFake_SetIpv4Result(TEST_IPV4);

    CHECK_TRUE(Resolve(TEST_ALTERNATE_HOST, TEST_PORT));

    CHECK_FALSE(SolidSyslogLwipSocketAddress_IsIpv6(result));
}

TEST(SolidSyslogLwipSocketDualStackResolver, ResolveFreesTheAnswerItWasGiven)
{
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(1U, LwipNetdbFake_FreeAddrInfoCallCount());
}

TEST(SolidSyslogLwipSocketDualStackResolver, AFailedLookupIsRefusedWithoutAnEvent)
{
    LwipNetdbFake_SetReturn(EAI_FAIL);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
    LONGS_EQUAL(0U, LwipNetdbFake_FreeAddrInfoCallCount());
}

TEST(SolidSyslogLwipSocketDualStackResolver, AFailedLookupLeavesTheCallersAddressAlone)
{
    LwipNetdbFake_SetIpv4Result(TEST_IPV4);
    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));
    LwipNetdbFake_SetReturn(EAI_FAIL);

    CHECK_FALSE(Resolve(TEST_ALTERNATE_HOST, TEST_ALTERNATE_PORT));

    LONGS_EQUAL(lwip_htons(TEST_PORT), Ipv4Result().sin_port);
    LONGS_EQUAL(lwip_htonl(TEST_IPV4_HOST_ORDER), Ipv4Result().sin_addr.s_addr);
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnAnswerInNeitherFamilyIsRefusedAndReported)
{
    LwipNetdbFake_SetResultFamily(TEST_OTHER_FAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogLwipSocketDualStackResolverErrorSource,
        SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
        SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
    );
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnAnswerInNeitherFamilyIsStillFreed)
{
    LwipNetdbFake_SetResultFamily(TEST_OTHER_FAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(1U, LwipNetdbFake_FreeAddrInfoCallCount());
}

TEST(SolidSyslogLwipSocketDualStackResolver, AnAnswerInNeitherFamilyLeavesTheCallersAddressAlone)
{
    LwipNetdbFake_SetResultFamily(TEST_OTHER_FAMILY);

    CHECK_FALSE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(0U, Ipv4Result().sin_port);
    LONGS_EQUAL(0U, Ipv4Result().sin_addr.s_addr);
}

TEST(SolidSyslogLwipSocketDualStackResolver, TheErrorSourceNamesItsDetailsThroughResolverErrors)
{
    CHECK(SolidSyslogResolverErrors_Name == SolidSyslogLwipSocketDualStackResolverErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogLwipSocketDualStackResolverPool)
{
    struct SolidSyslogResolver* pooled[SOLIDSYSLOG_RESOLVER_POOL_SIZE] = {};
    struct SolidSyslogResolver* overflow                              = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogLwipSocketDualStackResolver_Destroy(handle);
            }
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogLwipSocketDualStackResolver_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogLwipSocketDualStackResolverPool, FillingPoolThenOverflowReturnsTheNullResolver)
{
    FillPool();

    overflow = SolidSyslogLwipSocketDualStackResolver_Create();

    POINTERS_EQUAL(SolidSyslogNullResolver_Get(), overflow);
}

TEST(SolidSyslogLwipSocketDualStackResolverPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogLwipSocketDualStackResolver_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogLwipSocketDualStackResolverErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_RESOLVER_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogLwipSocketDualStackResolverPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogLwipSocketDualStackResolver_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipSocketDualStackResolverPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogLwipSocketDualStackResolver_Create();

    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_RESOLVER_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogLwipSocketDualStackResolverPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogLwipSocketDualStackResolver_Create();
    ConfigLockFake_Install();

    SolidSyslogLwipSocketDualStackResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipSocketDualStackResolverPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogLwipSocketDualStackResolver_Destroy((struct SolidSyslogResolver*) &stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogLwipSocketDualStackResolverPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogLwipSocketDualStackResolver_Destroy((struct SolidSyslogResolver*) &stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketDualStackResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogLwipSocketDualStackResolverPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogLwipSocketDualStackResolver_Create();
    SolidSyslogLwipSocketDualStackResolver_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogLwipSocketDualStackResolver_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketDualStackResolverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_RESOLVER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogLwipSocketDualStackResolverPool, ResolvingAfterDestroyIsASafeNoOp)
{
    struct SolidSyslogResolver* stale = SolidSyslogLwipSocketDualStackResolver_Create();
    struct SolidSyslogAddress* address = SolidSyslogLwipSocketAddress_Create();
    SolidSyslogLwipSocketDualStackResolver_Destroy(stale);
    LwipNetdbFake_Reset();

    bool resolved = SolidSyslogResolver_Resolve(
        stale,
        SOLIDSYSLOG_TRANSPORT_UDP,
        TEST_HOST,
        TEST_PORT,
        SOLIDSYSLOG_ADDRESS_CHOICE_FIRST,
        address
    );

    CHECK_FALSE(resolved);
    LONGS_EQUAL(0U, LwipNetdbFake_GetAddrInfoCallCount());
    SolidSyslogLwipSocketAddress_Destroy(address);
}
