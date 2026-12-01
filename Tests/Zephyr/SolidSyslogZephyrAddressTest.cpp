#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/net_ip.h>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAddressErrors.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogAddressErrors.h"
#include "SolidSyslogError.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrAddress)
{
    struct SolidSyslogAddress* address = nullptr;

    void setup() override
    {
        address = SolidSyslogZephyrAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogZephyrAddress_Destroy(address);
    }
};

// clang-format on

TEST(SolidSyslogZephyrAddress, AsSockaddrInRoundTripsBytes)
{
    struct net_sockaddr_in expected = {};
    expected.sin_family = NET_AF_INET;
    expected.sin_port = net_htons(514U);
    expected.sin_addr.s_addr = net_htonl(0x7F000001U);

    *SolidSyslogZephyrAddress_AsSockaddrIn(address) = expected;

    const struct net_sockaddr_in* actual = SolidSyslogZephyrAddress_AsConstSockaddrIn(address);
    MEMCMP_EQUAL(&expected, actual, sizeof(expected));
}

TEST(SolidSyslogZephyrAddress, CreateZeroesTheSockaddrFromAnyPriorSlotContents)
{
    struct net_sockaddr_in dirty = {};
    dirty.sin_family = NET_AF_INET;
    dirty.sin_port = net_htons(9999U);
    dirty.sin_addr.s_addr = net_htonl(0xDEADBEEFU);
    *SolidSyslogZephyrAddress_AsSockaddrIn(address) = dirty;
    SolidSyslogZephyrAddress_Destroy(address);

    address = SolidSyslogZephyrAddress_Create();

    struct net_sockaddr_in zeroes = {};
    MEMCMP_EQUAL(&zeroes, SolidSyslogZephyrAddress_AsConstSockaddrIn(address), sizeof(zeroes));
}

TEST(SolidSyslogZephyrAddress, TheErrorSourceNamesItsDetailsThroughAddressErrors)
{
    CHECK(SolidSyslogAddressErrors_Name == SolidSyslogZephyrAddressErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrAddressPool)
{
    struct SolidSyslogAddress* pooled[SOLIDSYSLOG_ADDRESS_POOL_SIZE] = {};
    struct SolidSyslogAddress* overflow                              = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrAddress_Destroy(handle);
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
            slot = SolidSyslogZephyrAddress_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrAddressPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogZephyrAddress_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogZephyrAddressPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrAddress_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrAddressErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_ADDRESS_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrAddressPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrAddress_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrAddressPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogZephyrAddress_Create();

    LONGS_EQUAL(SOLIDSYSLOG_ADDRESS_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_ADDRESS_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogZephyrAddressPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogZephyrAddress_Create();
    ConfigLockFake_Install();

    SolidSyslogZephyrAddress_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrAddressPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogZephyrAddress_Destroy(reinterpret_cast<struct SolidSyslogAddress*>(&stranger));

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrAddressPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogZephyrAddress_Destroy(reinterpret_cast<struct SolidSyslogAddress*>(&stranger));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrAddressErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrAddressPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogZephyrAddress_Create();
    SolidSyslogZephyrAddress_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrAddress_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrAddressErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
    );
}
