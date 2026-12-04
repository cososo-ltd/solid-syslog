#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogFile.h"
#include "SolidSyslogFileErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrFsFile.h"
#include "SolidSyslogZephyrFsFileErrors.h"
#include "ZephyrFsFake.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrFsFilePool)
{
    struct SolidSyslogFile* pooled[SOLIDSYSLOG_FILE_POOL_SIZE] = {};
    struct SolidSyslogFile* overflow = nullptr;

    void setup() override
    {
        ZephyrFsFake_Reset();
    }

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrFsFile_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogZephyrFsFile_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogZephyrFsFile_Create();
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrFsFilePool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = SolidSyslogZephyrFsFile_Create();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogZephyrFsFilePool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrFsFile_Create();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrFsFileErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_FILE_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrFsFilePool, DestroyingAHandleTwiceReportsTheSecond)
{
    pooled[0] = SolidSyslogZephyrFsFile_Create();
    SolidSyslogZephyrFsFile_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);
    SolidSyslogZephyrFsFile_Destroy(pooled[0]);
    pooled[0] = nullptr;
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
        &SolidSyslogZephyrFsFileErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_FILE_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrFsFilePool, FallbackOpenReturnsFalse)
{
    FillPool();
    overflow = SolidSyslogZephyrFsFile_Create();

    CHECK_FALSE(SolidSyslogFile_Open(overflow, "/lfs/anything.log"));
}

TEST(SolidSyslogZephyrFsFilePool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrFsFile_Create();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrFsFilePool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = SolidSyslogZephyrFsFile_Create();

    LONGS_EQUAL(SOLIDSYSLOG_FILE_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_FILE_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}
