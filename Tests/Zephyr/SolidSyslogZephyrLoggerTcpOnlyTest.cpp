#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>

#include <cstring>
#include <string>

#include "ErrorHandlerFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullSender.h"
#include "SolidSyslogSwitchingSender.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrLogger.h"
#include "SolidSyslogZephyrLoggerErrors.h"
#include "SyslogFieldParser.h"
#include "ZephyrClockFake.h"
#include "ZephyrKernelFake.h"
#include "ZephyrMutexFake.h"
#include "ZephyrSocketFake.h"

// The build this suite is of: TCP alone, no optional structured data, no
// collector named, capture undecided at boot, and a full buffer halts.
// Zephyr runs it before main.
extern "C" int ZephyrInitFake_RunAPPLICATION(void);

// clang-format off
TEST_GROUP(SolidSyslogZephyrLoggerTcpOnly)
{
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", "text"};

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrMutexFake_Reset();
        ZephyrClockFake_Reset();
        ZephyrKernelFake_Reset();
        (void) ZephyrInitFake_RunAPPLICATION();
    }

    void teardown() override
    {
        SolidSyslogZephyrLogger_Destroy();
    }

    static void NameTheCollectorAndCapture()
    {
        SolidSyslogZephyrLogger_SetHost("collector.test");
        SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
    }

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

TEST(SolidSyslogZephyrLoggerTcpOnly, ARecordLeavesOverTheStreamWithNoTransportSelected)
{
    NameTheCollectorAndCapture();

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
}

TEST(SolidSyslogZephyrLoggerTcpOnly, SelectingATransportTheBuildLeftOutIsReportedAndChangesNothing)
{
    NameTheCollectorAndCapture();
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrLogger_SelectTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_UDP);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrLoggerErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT
    );
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
}

static uint8_t SelectFirst(void* context)
{
    (void) context;
    return 0U;
}

TEST(SolidSyslogZephyrLoggerTcpOnly, ALoneTransportIsWiredDirectlyAndTakesNoSwitchingSender)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogSender* senders[] = {SolidSyslogNullSender_Get()};
    const struct SolidSyslogSwitchingSenderConfig config = {senders, 1U, SelectFirst, nullptr};

    struct SolidSyslogSender* switching = SolidSyslogSwitchingSender_Create(&config);
    SolidSyslogSwitchingSender_Destroy(switching);

    LONGS_EQUAL(0, ErrorHandlerFake_HandleCallCount());
}

TEST(SolidSyslogZephyrLoggerTcpOnly, ARecordIsHeldWhileCaptureIsUndecidedAndLeavesOnceItIsOn)
{
    SolidSyslogZephyrLogger_SetHost("collector.test");
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    CALLED_FAKE(ZephyrSocketFake_SendAll, NEVER);

    SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
}

// With no collector named the logger holds the first record, and the buffer
// fills behind it.
TEST(SolidSyslogZephyrLoggerTcpOnly, TheLoggerHaltsWhenTheBufferFillsBehindAHeldRecordAndKconfigChoosesHalt)
{
    SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    LogAFullSizeRecord();
    LogAFullSizeRecord();
    LogAFullSizeRecord();
    LogAFullSizeRecord();

    LONGS_EQUAL(SOLIDSYSLOG_SERVICE_HALTED, SolidSyslog_Service(SolidSyslogZephyrLogger_Get()));
}

TEST(SolidSyslogZephyrLoggerTcpOnly, ALogFormatsOnTheCallersStackAndLocksTheBufferAlone)
{
    SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
    ZephyrMutexFake_Reset();

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);

    CALLED_FAKE(ZephyrMutexFake_Lock, ONCE);
}
