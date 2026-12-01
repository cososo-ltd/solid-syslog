#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogMutex.h"
#include "SolidSyslogMutexDefinition.h"
#include "SolidSyslogMutexErrors.h"
#include "SolidSyslogNullMutex.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrMutex.h"
#include "SolidSyslogZephyrMutexErrors.h"
#include "ZephyrMutexFake.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrMutex)
{
    struct SolidSyslogMutex* mutex = nullptr;

    void setup() override
    {
        ZephyrMutexFake_Reset();
        mutex = SolidSyslogZephyrMutex_Create();
    }

    void teardown() override
    {
        SolidSyslogZephyrMutex_Destroy(mutex);
    }
};

// clang-format on

TEST(SolidSyslogZephyrMutex, CreateInitialisesAKernelMutexOnce)
{
    CALLED_FAKE(ZephyrMutexFake_Init, ONCE);
}

TEST(SolidSyslogZephyrMutex, LockLocksTheKernelMutexCreateInitialised)
{
    SolidSyslogMutex_Lock(mutex);

    CALLED_FAKE(ZephyrMutexFake_Lock, ONCE);
    POINTERS_EQUAL(ZephyrMutexFake_LastInitialised(), ZephyrMutexFake_LastLocked());
}

TEST(SolidSyslogZephyrMutex, LockWaitsForever)
{
    SolidSyslogMutex_Lock(mutex);

    CHECK_TRUE(ZephyrMutexFake_LastLockWaitedForever());
}

TEST(SolidSyslogZephyrMutex, UnlockUnlocksTheKernelMutexCreateInitialised)
{
    SolidSyslogMutex_Unlock(mutex);

    CALLED_FAKE(ZephyrMutexFake_Unlock, ONCE);
    POINTERS_EQUAL(ZephyrMutexFake_LastInitialised(), ZephyrMutexFake_LastUnlocked());
}

TEST(SolidSyslogZephyrMutex, ADestroyedMutexNoLongerReachesTheKernel)
{
    SolidSyslogZephyrMutex_Destroy(mutex);

    SolidSyslogMutex_Lock(mutex);
    SolidSyslogMutex_Unlock(mutex);
    mutex = SolidSyslogZephyrMutex_Create();

    CALLED_FAKE(ZephyrMutexFake_Lock, NEVER);
    CALLED_FAKE(ZephyrMutexFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrMutex, TheErrorSourceNamesItsDetailsThroughMutexErrors)
{
    CHECK(SolidSyslogMutexErrors_Name == SolidSyslogZephyrMutexErrorSource.DetailName);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrMutexPool)
{
    struct SolidSyslogMutex* pooled[SOLIDSYSLOG_MUTEX_POOL_SIZE] = {};
    struct SolidSyslogMutex* overflow                            = nullptr;

    void setup() override
    {
        ZephyrMutexFake_Reset();
    }

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrMutex_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogZephyrMutex_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogZephyrMutex_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrMutexPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogZephyrMutex_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogZephyrMutexPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrMutex_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrMutexErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_MUTEX_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrMutexPool, FallbackLockUnlockAreNoOps)
{
    FillPool();
    ZephyrMutexFake_Reset();
    overflow = SolidSyslogZephyrMutex_Create();

    SolidSyslogMutex_Lock(overflow);
    SolidSyslogMutex_Unlock(overflow);

    CALLED_FAKE(ZephyrMutexFake_Lock, NEVER);
    CALLED_FAKE(ZephyrMutexFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrMutexPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrMutex_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrMutexPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogZephyrMutex_Create();

    LONGS_EQUAL(SOLIDSYSLOG_MUTEX_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_MUTEX_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogZephyrMutexPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogZephyrMutex_Create();
    ConfigLockFake_Install();

    SolidSyslogZephyrMutex_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrMutexPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogMutex stranger = {};

    SolidSyslogZephyrMutex_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrMutexPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogMutex stranger = {};

    SolidSyslogZephyrMutex_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrMutexErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_MUTEX_ERROR_UNKNOWN_DESTROY
    );
}
