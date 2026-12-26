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
#include "ZephyrFsFake.h"
#include "ZephyrKernelFake.h"
#include "ZephyrLoggerApplicationFake.h"
#include "ZephyrMutexFake.h"
#include "ZephyrPsaFake.h"
#include "ZephyrSemFake.h"
#include "ZephyrSocketFake.h"

extern "C"
{
#include "SolidSyslogZephyrLoggerPrivate.h"
}

// The build this suite is of: UDP alone, with a store in files under the
// path prefix Kconfig names, sealed with HMAC-SHA-256 under the key Kconfig
// names, which therefore asks the application whether the store is ready,
// and the service thread. Its application starts with the store not ready.
// Zephyr runs it before main.
extern "C" int ZephyrInitFake_RunAPPLICATION(void);

// clang-format off
TEST_GROUP(SolidSyslogZephyrLoggerFileStore)
{
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", "text"};

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrMutexFake_Reset();
        ZephyrClockFake_Reset();
        ZephyrKernelFake_Reset();
        ZephyrFsFake_Reset();
        ZephyrSemFake_Reset();
        ZephyrPsaFake_Reset();
        // No file is there until the store makes it.
        ZephyrFsFake_SetStatResult(-ENOENT);
        ZephyrLoggerApplicationFake_Reset();
        ZephyrLoggerApplicationFake_SetHost("collector.test");
        ZephyrLoggerApplicationFake_SetStoreReady(false);
        (void) ZephyrInitFake_RunAPPLICATION();
        ZephyrSemFake_Reset();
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

TEST(SolidSyslogZephyrLoggerFileStore, TheStoreIsLeftAloneWhileTheApplicationAnswersThatItIsNotReady)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(0, ZephyrFsFake_OpenCallCount());
}

TEST(SolidSyslogZephyrLoggerFileStore, ARecordIsWrittenToAFileUnderThePrefixKconfigNames)
{
    ZephyrLoggerApplicationFake_SetStoreReady(true);
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrFsFake_WriteCallCount() > 0U);
    STRCMP_EQUAL("/lfs/syslog00.log", ZephyrFsFake_LastOpenPath());
}

// Nothing wakes the thread when the application's answer changes, so it looks again.
TEST(SolidSyslogZephyrLoggerFileStore, TheServiceThreadTriesAgainAfterAPauseWhileTheStoreIsNotReady)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ZephyrSemFake_Reset();

    SolidSyslogZephyrLoggerThread_ServiceOnce();

    CALLED_FAKE(ZephyrSemFake_Take, ONCE);
    CHECK_FALSE(ZephyrSemFake_LastTakeWaitedForever());
    LONGS_EQUAL(1000, ZephyrSemFake_LastTakeWaitMilliseconds());
}

TEST(SolidSyslogZephyrLoggerFileStore, ARecordIsSealedUnderTheKeyKconfigNames)
{
    ZephyrLoggerApplicationFake_SetStoreReady(true);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrPsaFake_MacComputeCallCount() > 0U);
    LONGS_EQUAL(0x30000001, ZephyrPsaFake_LastMacComputeKey());
}
