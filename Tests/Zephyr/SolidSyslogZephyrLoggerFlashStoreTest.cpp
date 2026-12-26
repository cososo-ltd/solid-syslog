#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cerrno>
#include <cstring>

#include "ErrorHandlerFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrLogger.h"
#include "ZephyrClockFake.h"
#include "ZephyrFlashFake.h"
#include "ZephyrKernelFake.h"
#include "ZephyrLoggerApplicationFake.h"
#include "ZephyrMutexFake.h"
#include "ZephyrSocketFake.h"

// The build this suite is of: UDP alone, with a store directly on the flash
// partition the devicetree chooses.
// Zephyr runs it before main.
extern "C" int ZephyrInitFake_RunAPPLICATION(void);

// clang-format off
TEST_GROUP(SolidSyslogZephyrLoggerFlashStore)
{
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", "text"};

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrMutexFake_Reset();
        ZephyrClockFake_Reset();
        ZephyrKernelFake_Reset();
        ZephyrFlashFake_Reset();
        // Eight blocks, each with room for the largest record.
        ZephyrFlashFake_SetPartition(0U, ZEPHYR_FLASH_FAKE_DEVICE_BYTES);
        ZephyrFlashFake_SetPageSizeFrom(0U, 4096U);
        ZephyrLoggerApplicationFake_Reset();
        ZephyrLoggerApplicationFake_SetHost("collector.test");
        (void) ZephyrInitFake_RunAPPLICATION();
    }

    void teardown() override
    {
        SolidSyslogZephyrLogger_Destroy();
    }

    // A message long enough to fill the largest record the build allows.
    static void LogAFullSizeRecord()
    {
        char longText[SOLIDSYSLOG_MAX_MESSAGE_SIZE + 1U];
        memset(longText, 'x', SOLIDSYSLOG_MAX_MESSAGE_SIZE);
        longText[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = '\0';
        struct SolidSyslogMessage full = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", longText};
        SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &full);
    }

    static void ServiceUntilIdle()
    {
        while (SolidSyslog_Service(SolidSyslogZephyrLogger_Get()) == SOLIDSYSLOG_SERVICE_READY)
        {
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrLoggerFlashStore, ARecordIsWrittenToThePartition)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrFlashFake_WriteCallCount() > 0U);
}

TEST(SolidSyslogZephyrLoggerFlashStore, ARecordTheCollectorDidNotTakeIsSentAfterARestart)
{
    ZephyrSocketFake_SetSendToFailure(ENETUNREACH);
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    SolidSyslogZephyrLogger_Destroy();
    ZephyrSocketFake_Reset();

    (void) ZephyrInitFake_RunAPPLICATION();
    ServiceUntilIdle();

    // Nothing has been logged since the restart, so what leaves was kept.
    CHECK_TRUE(ZephyrSocketFake_SendToCallCount() > 0U);
}

TEST(SolidSyslogZephyrLoggerFlashStore, AFullStoreKeepsTheBlocksKconfigAllowsAndRefusesTheNewRecord)
{
    ZephyrSocketFake_SetSendToFailure(ENETUNREACH);

    // More than three blocks hold, whatever message size the build allows.
    for (int record = 0; record < 32; record++)
    {
        LogAFullSizeRecord();
        ServiceUntilIdle();
    }

    // A block is erased as it is taken, and under Oldest more would be.
    LONGS_EQUAL(3, ZephyrFlashFake_EraseCallCount());
}

TEST(SolidSyslogZephyrLoggerFlashStore, NothingReachesThePartitionWhileTheApplicationHoldsTheStoreNotReady)
{
    SolidSyslogZephyrLogger_SetStoreReady(false);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(0, ZephyrFlashFake_ReadCallCount());
    LONGS_EQUAL(0, ZephyrFlashFake_WriteCallCount());
    LONGS_EQUAL(0, ZephyrSocketFake_SendToCallCount());
}

TEST(SolidSyslogZephyrLoggerFlashStore, ARecordLoggedWhileTheStoreWasNotReadyIsWrittenOnceItIs)
{
    SolidSyslogZephyrLogger_SetStoreReady(false);
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    SolidSyslogZephyrLogger_SetStoreReady(true);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrFlashFake_WriteCallCount() > 0U);
    LONGS_EQUAL(1, ZephyrSocketFake_SendToCallCount());
}
