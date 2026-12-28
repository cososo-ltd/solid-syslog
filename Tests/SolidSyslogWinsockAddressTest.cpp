#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogWinsockAddress.h"
#include "SolidSyslogWinsockAddressErrors.h"
#include "SolidSyslogWinsockAddressPrivate.h"
#include "SolidSyslogAddressErrors.h"
#include "SolidSyslogError.h"

// clang-format off
TEST_GROUP(SolidSyslogWinsockAddress)
{
    struct SolidSyslogAddress* address = nullptr;

    void setup() override
    {
        address = SolidSyslogWinsockAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogWinsockAddress_Destroy(address);
    }

    void HoldAnIpv4Destination() const
    {
        struct sockaddr_in sin = {};
        sin.sin_family         = AF_INET;
        SolidSyslogWinsockAddress_SetSockaddrIn(address, &sin);
    }
};

// clang-format on

TEST(SolidSyslogWinsockAddress, CreateReturnsNonNull)
{
    CHECK(address != nullptr);
}

TEST(SolidSyslogWinsockAddress, SetSockaddrInRoundTripsBytes)
{
    struct sockaddr_in expected = {};
    expected.sin_family = AF_INET;
    expected.sin_port = htons(514U);
    expected.sin_addr.s_addr = htonl(0x7F000001U);

    SolidSyslogWinsockAddress_SetSockaddrIn(address, &expected);

    MEMCMP_EQUAL(&expected, SolidSyslogWinsockAddress_AsConstSockaddr(address), sizeof(expected));
}

TEST(SolidSyslogWinsockAddress, CreateZeroesTheSockaddrFromAnyPriorSlotContents)
{
    struct sockaddr_in dirty = {};
    dirty.sin_family = AF_INET;
    dirty.sin_port = htons(9999U);
    dirty.sin_addr.s_addr = htonl(0xDEADBEEFU);
    SolidSyslogWinsockAddress_SetSockaddrIn(address, &dirty);
    SolidSyslogWinsockAddress_Destroy(address);

    address = SolidSyslogWinsockAddress_Create();

    struct sockaddr_in zeroes = {};
    MEMCMP_EQUAL(&zeroes, SolidSyslogWinsockAddress_AsConstSockaddr(address), sizeof(zeroes));
}

TEST(SolidSyslogWinsockAddress, AsSockaddrIn6RoundTripsBytes)
{
    struct sockaddr_in6 expected = {};
    expected.sin6_family = AF_INET6;
    expected.sin6_port = htons(514U);
    expected.sin6_scope_id = 3U;
    inet_pton(AF_INET6, "2001:db8::1", &expected.sin6_addr);

    *SolidSyslogWinsockAddress_AsSockaddrIn6(address) = expected;

    const struct sockaddr_in6* actual = SolidSyslogWinsockAddress_AsConstSockaddrIn6(address);
    MEMCMP_EQUAL(&expected, actual, sizeof(expected));
}

TEST(SolidSyslogWinsockAddress, CreateZeroesAnIpv6SockaddrFromAnyPriorSlotContents)
{
    struct sockaddr_in6 dirty = {};
    dirty.sin6_family = AF_INET6;
    dirty.sin6_port = htons(9999U);
    dirty.sin6_scope_id = 0xDEADBEEFU;
    inet_pton(AF_INET6, "2001:db8:dead:beef:dead:beef:dead:beef", &dirty.sin6_addr);
    *SolidSyslogWinsockAddress_AsSockaddrIn6(address) = dirty;
    SolidSyslogWinsockAddress_Destroy(address);

    address = SolidSyslogWinsockAddress_Create();

    struct sockaddr_in6 zeroes = {};
    MEMCMP_EQUAL(&zeroes, SolidSyslogWinsockAddress_AsConstSockaddrIn6(address), sizeof(zeroes));
}

TEST(SolidSyslogWinsockAddress, AnAddressNothingHasBeenWrittenToIsNotIpv6)
{
    CHECK_FALSE(SolidSyslogWinsockAddress_IsIpv6(address));
}

TEST(SolidSyslogWinsockAddress, AnAddressHoldingAnIpv4DestinationIsNotIpv6)
{
    HoldAnIpv4Destination();

    CHECK_FALSE(SolidSyslogWinsockAddress_IsIpv6(address));
}

TEST(SolidSyslogWinsockAddress, AnAddressHoldingAnIpv6DestinationIsIpv6)
{
    SolidSyslogWinsockAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    CHECK_TRUE(SolidSyslogWinsockAddress_IsIpv6(address));
}

TEST(SolidSyslogWinsockAddress, TheFamilyOfAnIpv4DestinationIsAfInet)
{
    HoldAnIpv4Destination();

    LONGS_EQUAL(AF_INET, SolidSyslogWinsockAddress_Family(address));
}

TEST(SolidSyslogWinsockAddress, TheFamilyOfAnIpv6DestinationIsAfInet6)
{
    SolidSyslogWinsockAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(AF_INET6, SolidSyslogWinsockAddress_Family(address));
}

TEST(SolidSyslogWinsockAddress, TheFamilyOfAnAddressNothingHasBeenWrittenToIsAfInet)
{
    LONGS_EQUAL(AF_INET, SolidSyslogWinsockAddress_Family(address));
}

TEST(SolidSyslogWinsockAddress, TheLengthOfAnIpv4DestinationIsThatOfSockaddrIn)
{
    HoldAnIpv4Destination();

    LONGS_EQUAL(sizeof(struct sockaddr_in), SolidSyslogWinsockAddress_Length(address));
}

TEST(SolidSyslogWinsockAddress, TheLengthOfAnIpv6DestinationIsThatOfSockaddrIn6)
{
    SolidSyslogWinsockAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(sizeof(struct sockaddr_in6), SolidSyslogWinsockAddress_Length(address));
}

TEST(SolidSyslogWinsockAddress, AsConstSockaddrReadsWhicheverFamilyIsHeld)
{
    SolidSyslogWinsockAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(AF_INET6, SolidSyslogWinsockAddress_AsConstSockaddr(address)->sa_family);
}

TEST(SolidSyslogWinsockAddress, TheErrorSourceNamesItsDetailsThroughAddressErrors)
{
    CHECK(SolidSyslogAddressErrors_Name == SolidSyslogWinsockAddressErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogWinsockAddressPool)
{
    struct SolidSyslogAddress* pooled[SOLIDSYSLOG_ADDRESS_POOL_SIZE] = {};
    struct SolidSyslogAddress* overflow                              = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogWinsockAddress_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogWinsockAddress_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogWinsockAddress_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogWinsockAddressPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogWinsockAddress_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogWinsockAddressPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogWinsockAddress_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogWinsockAddressErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_ADDRESS_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogWinsockAddressPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogWinsockAddress_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockAddressPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogWinsockAddress_Create();

    LONGS_EQUAL(SOLIDSYSLOG_ADDRESS_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_ADDRESS_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogWinsockAddressPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogWinsockAddress_Create();
    ConfigLockFake_Install();

    SolidSyslogWinsockAddress_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogWinsockAddressPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogWinsockAddress_Destroy(reinterpret_cast<struct SolidSyslogAddress*>(&stranger));

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogWinsockAddressPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogWinsockAddress_Destroy(reinterpret_cast<struct SolidSyslogAddress*>(&stranger));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockAddressErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogWinsockAddressPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogWinsockAddress_Create();
    SolidSyslogWinsockAddress_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogWinsockAddress_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogWinsockAddressErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
    );
}
