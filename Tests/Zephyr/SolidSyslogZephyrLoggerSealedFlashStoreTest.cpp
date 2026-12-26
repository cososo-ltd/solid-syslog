#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "ErrorHandlerFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrLogger.h"
#include "ZephyrClockFake.h"
#include "ZephyrFlashFake.h"
#include "ZephyrKernelFake.h"
#include "ZephyrLoggerApplicationFake.h"
#include "ZephyrMutexFake.h"
#include "ZephyrPsaFake.h"
#include "ZephyrSocketFake.h"

// The build this suite is of: UDP alone, with a store directly on the flash
// partition the devicetree chooses, sealed with AES-256-GCM under the key
// Kconfig names, which therefore asks the application whether the store is
// ready. Its application starts with the store not ready.
// Zephyr runs it before main.
extern "C" int ZephyrInitFake_RunAPPLICATION(void);

// clang-format off
TEST_GROUP(SolidSyslogZephyrLoggerSealedFlashStore)
{
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", "text"};

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrMutexFake_Reset();
        ZephyrClockFake_Reset();
        ZephyrKernelFake_Reset();
        ZephyrFlashFake_Reset();
        ZephyrPsaFake_Reset();
        ZephyrFlashFake_SetPartition(0U, ZEPHYR_FLASH_FAKE_DEVICE_BYTES);
        ZephyrFlashFake_SetPageSizeFrom(0U, 4096U);
        ZephyrLoggerApplicationFake_Reset();
        ZephyrLoggerApplicationFake_SetHost("collector.test");
        ZephyrLoggerApplicationFake_SetStoreReady(false);
        (void) ZephyrInitFake_RunAPPLICATION();
    }

    void teardown() override
    {
        SolidSyslogZephyrLogger_Destroy();
    }

    static void ServiceUntilIdle()
    {
        while (SolidSyslog_Service(SolidSyslogZephyrLogger_Get()) == SOLIDSYSLOG_SERVICE_READY)
        {
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrLoggerSealedFlashStore, ARecordIsEncryptedUnderTheKeyKconfigNames)
{
    ZephyrLoggerApplicationFake_SetStoreReady(true);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrPsaFake_AeadEncryptCallCount() > 0U);
    LONGS_EQUAL(0x30000002, ZephyrPsaFake_LastAeadEncrypt()->Key);
}

TEST(SolidSyslogZephyrLoggerSealedFlashStore, NothingReachesThePartitionWhileTheApplicationAnswersThatTheStoreIsNotReady)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(0, ZephyrFlashFake_ReadCallCount());
    LONGS_EQUAL(0, ZephyrFlashFake_WriteCallCount());
    LONGS_EQUAL(0, ZephyrSocketFake_SendToCallCount());
}

TEST(SolidSyslogZephyrLoggerSealedFlashStore, ARecordLoggedWhileTheStoreWasNotReadyIsWrittenOnceTheApplicationAnswersThatItIs)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    ZephyrLoggerApplicationFake_SetStoreReady(true);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrFlashFake_WriteCallCount() > 0U);
    LONGS_EQUAL(1, ZephyrSocketFake_SendToCallCount());
}
