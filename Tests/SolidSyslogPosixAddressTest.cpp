#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPosixAddress.h"
#include "SolidSyslogPosixAddressErrors.h"
#include "SolidSyslogPosixAddressPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogAddressErrors.h"
#include "SolidSyslogError.h"

// clang-format off
TEST_GROUP(SolidSyslogPosixAddress)
{
    struct SolidSyslogAddress* address = nullptr;

    void setup() override
    {
        address = SolidSyslogPosixAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogPosixAddress_Destroy(address);
    }

    void HoldAnIpv4Destination() const
    {
        struct sockaddr_in sin = {};
        sin.sin_family         = AF_INET;
        SolidSyslogPosixAddress_SetSockaddrIn(address, &sin);
    }
};

// clang-format on

TEST(SolidSyslogPosixAddress, CreateReturnsNonNull)
{
    CHECK(address != nullptr);
}

TEST(SolidSyslogPosixAddress, SetSockaddrInRoundTripsBytes)
{
    struct sockaddr_in expected = {};
    expected.sin_family = AF_INET;
    expected.sin_port = htons(514U);
    expected.sin_addr.s_addr = htonl(0x7F000001U);

    SolidSyslogPosixAddress_SetSockaddrIn(address, &expected);

    MEMCMP_EQUAL(&expected, SolidSyslogPosixAddress_AsConstSockaddr(address), sizeof(expected));
}

TEST(SolidSyslogPosixAddress, CreateZeroesTheSockaddrFromAnyPriorSlotContents)
{
    struct sockaddr_in dirty = {};
    dirty.sin_family = AF_INET;
    dirty.sin_port = htons(9999U);
    dirty.sin_addr.s_addr = htonl(0xDEADBEEFU);
    SolidSyslogPosixAddress_SetSockaddrIn(address, &dirty);
    SolidSyslogPosixAddress_Destroy(address);

    address = SolidSyslogPosixAddress_Create();

    struct sockaddr_in zeroes = {};
    MEMCMP_EQUAL(&zeroes, SolidSyslogPosixAddress_AsConstSockaddr(address), sizeof(zeroes));
}

TEST(SolidSyslogPosixAddress, AsSockaddrIn6RoundTripsBytes)
{
    struct sockaddr_in6 expected = {};
    expected.sin6_family = AF_INET6;
    expected.sin6_port = htons(514U);
    expected.sin6_scope_id = 3U;
    inet_pton(AF_INET6, "2001:db8::1", &expected.sin6_addr);

    *SolidSyslogPosixAddress_AsSockaddrIn6(address) = expected;

    const struct sockaddr_in6* actual = SolidSyslogPosixAddress_AsConstSockaddrIn6(address);
    MEMCMP_EQUAL(&expected, actual, sizeof(expected));
}

TEST(SolidSyslogPosixAddress, CreateZeroesAnIpv6SockaddrFromAnyPriorSlotContents)
{
    struct sockaddr_in6 dirty = {};
    dirty.sin6_family = AF_INET6;
    dirty.sin6_port = htons(9999U);
    dirty.sin6_scope_id = 0xDEADBEEFU;
    inet_pton(AF_INET6, "2001:db8:dead:beef:dead:beef:dead:beef", &dirty.sin6_addr);
    *SolidSyslogPosixAddress_AsSockaddrIn6(address) = dirty;
    SolidSyslogPosixAddress_Destroy(address);

    address = SolidSyslogPosixAddress_Create();

    struct sockaddr_in6 zeroes = {};
    MEMCMP_EQUAL(&zeroes, SolidSyslogPosixAddress_AsConstSockaddrIn6(address), sizeof(zeroes));
}

TEST(SolidSyslogPosixAddress, AnAddressNothingHasBeenWrittenToIsNotIpv6)
{
    CHECK_FALSE(SolidSyslogPosixAddress_IsIpv6(address));
}

TEST(SolidSyslogPosixAddress, AnAddressHoldingAnIpv4DestinationIsNotIpv6)
{
    HoldAnIpv4Destination();

    CHECK_FALSE(SolidSyslogPosixAddress_IsIpv6(address));
}

TEST(SolidSyslogPosixAddress, AnAddressHoldingAnIpv6DestinationIsIpv6)
{
    SolidSyslogPosixAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    CHECK_TRUE(SolidSyslogPosixAddress_IsIpv6(address));
}

TEST(SolidSyslogPosixAddress, TheFamilyOfAnIpv4DestinationIsAfInet)
{
    HoldAnIpv4Destination();

    LONGS_EQUAL(AF_INET, SolidSyslogPosixAddress_Family(address));
}

TEST(SolidSyslogPosixAddress, TheFamilyOfAnIpv6DestinationIsAfInet6)
{
    SolidSyslogPosixAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(AF_INET6, SolidSyslogPosixAddress_Family(address));
}

TEST(SolidSyslogPosixAddress, TheFamilyOfAnAddressNothingHasBeenWrittenToIsAfInet)
{
    LONGS_EQUAL(AF_INET, SolidSyslogPosixAddress_Family(address));
}

TEST(SolidSyslogPosixAddress, TheLengthOfAnIpv4DestinationIsThatOfSockaddrIn)
{
    HoldAnIpv4Destination();

    LONGS_EQUAL(sizeof(struct sockaddr_in), SolidSyslogPosixAddress_Length(address));
}

TEST(SolidSyslogPosixAddress, TheLengthOfAnIpv6DestinationIsThatOfSockaddrIn6)
{
    SolidSyslogPosixAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(sizeof(struct sockaddr_in6), SolidSyslogPosixAddress_Length(address));
}

TEST(SolidSyslogPosixAddress, AsConstSockaddrReadsWhicheverFamilyIsHeld)
{
    SolidSyslogPosixAddress_AsSockaddrIn6(address)->sin6_family = AF_INET6;

    LONGS_EQUAL(AF_INET6, SolidSyslogPosixAddress_AsConstSockaddr(address)->sa_family);
}

TEST(SolidSyslogPosixAddress, TheErrorSourceNamesItsDetailsThroughAddressErrors)
{
    CHECK(SolidSyslogAddressErrors_Name == SolidSyslogPosixAddressErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogPosixAddressPool)
{
    struct SolidSyslogAddress* pooled[SOLIDSYSLOG_ADDRESS_POOL_SIZE] = {};
    struct SolidSyslogAddress* overflow                              = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogPosixAddress_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogPosixAddress_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogPosixAddress_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogPosixAddressPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogPosixAddress_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogPosixAddressPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogPosixAddress_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogPosixAddressErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_ADDRESS_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogPosixAddressPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogPosixAddress_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogPosixAddressPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogPosixAddress_Create();

    LONGS_EQUAL(SOLIDSYSLOG_ADDRESS_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_ADDRESS_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogPosixAddressPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogPosixAddress_Create();
    ConfigLockFake_Install();

    SolidSyslogPosixAddress_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogPosixAddressPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogPosixAddress_Destroy(reinterpret_cast<struct SolidSyslogAddress*>(&stranger));

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogPosixAddressPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogPosixAddress_Destroy(reinterpret_cast<struct SolidSyslogAddress*>(&stranger));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixAddressErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogPosixAddressPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogPosixAddress_Create();
    SolidSyslogPosixAddress_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogPosixAddress_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixAddressErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
    );
}
