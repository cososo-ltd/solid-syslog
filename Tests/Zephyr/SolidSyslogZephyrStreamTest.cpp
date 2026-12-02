#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>

#include <cstdint>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "ZephyrSocketFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrStream.h"
#include "SolidSyslogZephyrStreamErrors.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrStream)
{
    struct SolidSyslogStream*  stream  = nullptr;
    struct SolidSyslogAddress* address = nullptr;

    void setup() override
    {
        ZephyrSocketFake_Reset();
        stream  = SolidSyslogZephyrStream_Create(nullptr);
        address = SolidSyslogZephyrAddress_Create();
        // Installed after the pool draws above, so an event count starts clean.
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogZephyrAddress_Destroy(address);
        SolidSyslogZephyrStream_Destroy(stream);
    }

    [[nodiscard]] bool Open() const
    {
        return SolidSyslogStream_Open(stream, address);
    }
};

// clang-format on

TEST(SolidSyslogZephyrStream, OpenTakesAnIpv4TcpSocket)
{
    CHECK_TRUE(Open());

    LONGS_EQUAL(1U, ZephyrSocketFake_SocketCallCount());
    LONGS_EQUAL(NET_AF_INET, ZephyrSocketFake_LastSocketFamily());
    LONGS_EQUAL(NET_SOCK_STREAM, ZephyrSocketFake_LastSocketType());
    LONGS_EQUAL(NET_IPPROTO_TCP, ZephyrSocketFake_LastSocketProtocol());
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrStreamPool)
{
    struct SolidSyslogStream* pooled[SOLIDSYSLOG_TCP_STREAM_POOL_SIZE] = {};
    struct SolidSyslogStream* overflow                               = nullptr;

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrStream_Destroy(handle);
            }
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogZephyrStream_Create(nullptr);
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrStreamPool, FillingPoolThenOverflowReturnsTheNullStream)
{
    FillPool();

    overflow = SolidSyslogZephyrStream_Create(nullptr);

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), overflow);
}

TEST(SolidSyslogZephyrStreamPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrStream_Create(nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrStreamPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrStream_Create(nullptr);

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrStreamPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogZephyrStream_Create(nullptr);

    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_TCP_STREAM_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogZephyrStreamPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogZephyrStream_Create(nullptr);
    ConfigLockFake_Install();

    SolidSyslogZephyrStream_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrStreamPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    char stranger = 0;

    SolidSyslogZephyrStream_Destroy(reinterpret_cast<struct SolidSyslogStream*>(&stranger));

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrStreamPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    char stranger = 0;

    SolidSyslogZephyrStream_Destroy(reinterpret_cast<struct SolidSyslogStream*>(&stranger));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_TCP_STREAM_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrStreamPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogZephyrStream_Create(nullptr);
    SolidSyslogZephyrStream_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrStream_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_TCP_STREAM_ERROR_UNKNOWN_DESTROY
    );
}
