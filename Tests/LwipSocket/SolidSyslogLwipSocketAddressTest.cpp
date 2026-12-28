#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "lwip/sockets.h"

#include <cstdint>
#include <cstring>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipSocketAddress.h"
#include "SolidSyslogLwipSocketAddressErrors.h"
#include "SolidSyslogLwipSocketAddressPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogAddressErrors.h"
#include "SolidSyslogError.h"

// 2001:db8::1, in the documentation prefix.
static const uint8_t TEST_IPV6_BYTES[16] =
    {0x20U, 0x01U, 0x0DU, 0xB8U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0x01U};

// clang-format off
TEST_GROUP(SolidSyslogLwipSocketAddress)
{
    struct SolidSyslogAddress* address = nullptr;

    void setup() override
    {
        address = SolidSyslogLwipSocketAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogLwipSocketAddress_Destroy(address);
    }
};

// clang-format on

TEST(SolidSyslogLwipSocketAddress, CreateReturnsNonNull)
{
    CHECK(address != nullptr);
}

TEST(SolidSyslogLwipSocketAddress, AsSockaddrInRoundTripsBytes)
{
    struct sockaddr_in expected = {};
    expected.sin_family = AF_INET;
    expected.sin_port = lwip_htons(514U);
    expected.sin_addr.s_addr = lwip_htonl(0x7F000001U);

    *SolidSyslogLwipSocketAddress_AsSockaddrIn(address) = expected;

    const struct sockaddr_in* actual = SolidSyslogLwipSocketAddress_AsConstSockaddrIn(address);
    MEMCMP_EQUAL(&expected, actual, sizeof(expected));
}

TEST(SolidSyslogLwipSocketAddress, CreateZeroesTheSockaddrFromAnyPriorSlotContents)
{
    struct sockaddr_in dirty = {};
    dirty.sin_family = AF_INET;
    dirty.sin_port = lwip_htons(9999U);
    dirty.sin_addr.s_addr = lwip_htonl(0xDEADBEEFU);
    *SolidSyslogLwipSocketAddress_AsSockaddrIn(address) = dirty;
    SolidSyslogLwipSocketAddress_Destroy(address);

    address = SolidSyslogLwipSocketAddress_Create();

    struct sockaddr_in zeroes = {};
    MEMCMP_EQUAL(&zeroes, SolidSyslogLwipSocketAddress_AsConstSockaddrIn(address), sizeof(zeroes));
}

TEST(SolidSyslogLwipSocketAddress, AsSockaddrIn6RoundTripsBytes)
{
    struct sockaddr_in6 expected = {};
    expected.sin6_family = AF_INET6;
    expected.sin6_port = lwip_htons(514U);
    expected.sin6_scope_id = 3U;
    memcpy(&expected.sin6_addr, TEST_IPV6_BYTES, sizeof(TEST_IPV6_BYTES));

    *SolidSyslogLwipSocketAddress_AsSockaddrIn6(address) = expected;

    const struct sockaddr_in6* actual = SolidSyslogLwipSocketAddress_AsConstSockaddrIn6(address);
    MEMCMP_EQUAL(&expected, actual, sizeof(expected));
}

TEST(SolidSyslogLwipSocketAddress, CreateZeroesAnIpv6SockaddrFromAnyPriorSlotContents)
{
    struct sockaddr_in6 dirty = {};
    dirty.sin6_family = AF_INET6;
    dirty.sin6_port = lwip_htons(9999U);
    dirty.sin6_scope_id = 0xDEADBEEFU;
    memcpy(&dirty.sin6_addr, TEST_IPV6_BYTES, sizeof(TEST_IPV6_BYTES));
    *SolidSyslogLwipSocketAddress_AsSockaddrIn6(address) = dirty;
    SolidSyslogLwipSocketAddress_Destroy(address);

    address = SolidSyslogLwipSocketAddress_Create();

    struct sockaddr_in6 zeroes = {};
    MEMCMP_EQUAL(&zeroes, SolidSyslogLwipSocketAddress_AsConstSockaddrIn6(address), sizeof(zeroes));
}

TEST(SolidSyslogLwipSocketAddress, AnAddressNothingHasBeenWrittenToIsNotIpv6)
{
    CHECK_FALSE(SolidSyslogLwipSocketAddress_IsIpv6(address));
}

TEST(SolidSyslogLwipSocketAddress, AnAddressHoldingAnIpv4DestinationIsNotIpv6)
{
    SolidSyslogLwipSocketAddress_AsSockaddrIn(address)->sin_family = AF_INET;

    CHECK_FALSE(SolidSyslogLwipSocketAddress_IsIpv6(address));
}

TEST(SolidSyslogLwipSocketAddress, AnAddressHoldingAnIpv6DestinationIsIpv6)
{
    SolidSyslogLwipSocketAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    CHECK_TRUE(SolidSyslogLwipSocketAddress_IsIpv6(address));
}

TEST(SolidSyslogLwipSocketAddress, TheFamilyOfAnIpv4DestinationIsAfInet)
{
    SolidSyslogLwipSocketAddress_AsSockaddrIn(address)->sin_family = AF_INET;

    LONGS_EQUAL(AF_INET, SolidSyslogLwipSocketAddress_Family(address));
}

TEST(SolidSyslogLwipSocketAddress, TheFamilyOfAnIpv6DestinationIsAfInet6)
{
    SolidSyslogLwipSocketAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(AF_INET6, SolidSyslogLwipSocketAddress_Family(address));
}

TEST(SolidSyslogLwipSocketAddress, TheFamilyOfAnAddressNothingHasBeenWrittenToIsAfInet)
{
    LONGS_EQUAL(AF_INET, SolidSyslogLwipSocketAddress_Family(address));
}

TEST(SolidSyslogLwipSocketAddress, TheLengthOfAnIpv4DestinationIsThatOfSockaddrIn)
{
    SolidSyslogLwipSocketAddress_AsSockaddrIn(address)->sin_family = AF_INET;

    LONGS_EQUAL(sizeof(struct sockaddr_in), SolidSyslogLwipSocketAddress_Length(address));
}

TEST(SolidSyslogLwipSocketAddress, TheLengthOfAnIpv6DestinationIsThatOfSockaddrIn6)
{
    SolidSyslogLwipSocketAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(sizeof(struct sockaddr_in6), SolidSyslogLwipSocketAddress_Length(address));
}

TEST(SolidSyslogLwipSocketAddress, AsConstSockaddrReadsWhicheverFamilyIsHeld)
{
    SolidSyslogLwipSocketAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(AF_INET6, SolidSyslogLwipSocketAddress_AsConstSockaddr(address)->sa_family);
}

TEST(SolidSyslogLwipSocketAddress, TheErrorSourceNamesItsDetailsThroughAddressErrors)
{
    CHECK(SolidSyslogAddressErrors_Name == SolidSyslogLwipSocketAddressErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogLwipSocketAddressPool)
{
    struct SolidSyslogAddress* pooled[SOLIDSYSLOG_ADDRESS_POOL_SIZE] = {};
    struct SolidSyslogAddress* overflow                              = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogLwipSocketAddress_Destroy(handle);
            }
        }
        // overflow is the shared fallback, not a pool slot, so releasing it would
        // only report an unknown destroy. The resolver's pool group leaves its own
        // overflow alone for the same reason.
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogLwipSocketAddress_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogLwipSocketAddressPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogLwipSocketAddress_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogLwipSocketAddressPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogLwipSocketAddress_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogLwipSocketAddressErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_ADDRESS_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogLwipSocketAddressPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogLwipSocketAddress_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipSocketAddressPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogLwipSocketAddress_Create();

    LONGS_EQUAL(SOLIDSYSLOG_ADDRESS_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_ADDRESS_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogLwipSocketAddressPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogLwipSocketAddress_Create();
    ConfigLockFake_Install();

    SolidSyslogLwipSocketAddress_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogLwipSocketAddressPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogLwipSocketAddress_Destroy((struct SolidSyslogAddress*) &stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogLwipSocketAddressPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogLwipSocketAddress_Destroy((struct SolidSyslogAddress*) &stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketAddressErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogLwipSocketAddressPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogLwipSocketAddress_Create();
    SolidSyslogLwipSocketAddress_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogLwipSocketAddress_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLwipSocketAddressErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
    );
}
