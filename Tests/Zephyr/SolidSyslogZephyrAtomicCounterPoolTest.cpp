#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogAtomicCounter.h"
#include "SolidSyslogAtomicCounterDefinition.h"
#include "SolidSyslogAtomicCounterErrors.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAtomicCounter.h"
#include "SolidSyslogZephyrAtomicCounterErrors.h"
#include "ZephyrAtomicFake.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrAtomicCounterPool)
{
    struct SolidSyslogAtomicCounter* pooled[SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE] = {};
    struct SolidSyslogAtomicCounter* overflow                                     = nullptr;

    void setup() override
    {
        ZephyrAtomicFake_Reset();
    }

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrAtomicCounter_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogZephyrAtomicCounter_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogZephyrAtomicCounter_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrAtomicCounterPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogZephyrAtomicCounter_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogZephyrAtomicCounterPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrAtomicCounter_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrAtomicCounterErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_ATOMIC_COUNTER_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrAtomicCounterPool, FallbackIncrementReturnsOne)
{
    FillPool();
    overflow = SolidSyslogZephyrAtomicCounter_Create();

    LONGS_EQUAL(1U, SolidSyslogAtomicCounter_Increment(overflow));
}

TEST(SolidSyslogZephyrAtomicCounterPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrAtomicCounter_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrAtomicCounterPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogZephyrAtomicCounter_Create();

    LONGS_EQUAL(SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_ATOMIC_COUNTER_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogZephyrAtomicCounterPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = SolidSyslogZephyrAtomicCounter_Create();
    ConfigLockFake_Install();

    SolidSyslogZephyrAtomicCounter_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrAtomicCounterPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogAtomicCounter stranger = {};

    SolidSyslogZephyrAtomicCounter_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrAtomicCounterPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogAtomicCounter stranger = {};

    SolidSyslogZephyrAtomicCounter_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrAtomicCounterErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ATOMIC_COUNTER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrAtomicCounterPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogZephyrAtomicCounter_Create();
    SolidSyslogZephyrAtomicCounter_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrAtomicCounter_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrAtomicCounterErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ATOMIC_COUNTER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrAtomicCounterPool, IncrementAfterDestroyActsAsNullCounter)
{
    struct SolidSyslogAtomicCounter* stale = SolidSyslogZephyrAtomicCounter_Create();
    (void) SolidSyslogAtomicCounter_Increment(stale);
    (void) SolidSyslogAtomicCounter_Increment(stale);
    SolidSyslogZephyrAtomicCounter_Destroy(stale);

    LONGS_EQUAL(1U, SolidSyslogAtomicCounter_Increment(stale));
}
