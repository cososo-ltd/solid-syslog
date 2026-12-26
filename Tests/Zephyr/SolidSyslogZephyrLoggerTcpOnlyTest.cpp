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
#include "SolidSyslogZephyrLoggerApplication.h"
#include "SolidSyslogZephyrLoggerErrors.h"
#include "SolidSyslogZephyrMutex.h"
#include "SolidSyslogZephyrMutexErrors.h"
#include "SyslogFieldParser.h"
#include "ZephyrClockFake.h"
#include "ZephyrKernelFake.h"
#include "ZephyrLoggerApplicationErrorFake.h"
#include "ZephyrLoggerApplicationFake.h"
#include "ZephyrMutexFake.h"
#include "ZephyrSocketFake.h"

// The build this suite is of: TCP alone, no optional structured data, and a
// full buffer halts. Its application starts with no collector and with
// capture undecided.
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
        ZephyrLoggerApplicationFake_Reset();
        ZephyrLoggerApplicationFake_SetCaptureState(SOLIDSYSLOG_CAPTURE_UNDECIDED);
        (void) ZephyrInitFake_RunAPPLICATION();
    }

    void teardown() override
    {
        SolidSyslogZephyrLogger_Destroy();
    }

    static void NameTheCollectorAndCapture()
    {
        ZephyrLoggerApplicationFake_SetHost("collector.test");
        ZephyrLoggerApplicationFake_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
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

TEST(SolidSyslogZephyrLoggerTcpOnly, ARecordLeavesOverTheStreamWhenTheApplicationLeavesTheTransportToKconfig)
{
    NameTheCollectorAndCapture();

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
}

TEST(SolidSyslogZephyrLoggerTcpOnly, TheCollectorIsHandedOverHoldingKconfigsTransportAndNothingElse)
{
    NameTheCollectorAndCapture();
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    const struct SolidSyslogZephyrLoggerCollector* given = ZephyrLoggerApplicationFake_CollectorAsGiven();

    LONGS_EQUAL(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TCP, given->Transport);
    STRCMP_EQUAL("", given->Host);
    LONGS_EQUAL(0, given->Port);
    STRCMP_EQUAL("", given->TlsPeerName);
}

TEST(SolidSyslogZephyrLoggerTcpOnly, ATransportTheBuildLeftOutIsReportedAndKconfigsIsUsed)
{
    NameTheCollectorAndCapture();
    ErrorHandlerFake_Install(nullptr);
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_UDP);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrLoggerErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT
    );
    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
}

// The logger installs the application's handler before it creates anything:
// the mutex is the first thing it creates, and here there is none left.
TEST(SolidSyslogZephyrLoggerTcpOnly, AFaultMetWhileTheLoggerIsCreatedReachesTheApplication)
{
    SolidSyslogZephyrLogger_Destroy();
    SolidSyslog_SetErrorHandler(nullptr, nullptr);
    struct SolidSyslogMutex* held[SOLIDSYSLOG_MUTEX_POOL_SIZE];
    for (auto& mutex : held)
    {
        mutex = SolidSyslogZephyrMutex_Create();
    }
    ZephyrLoggerApplicationErrorFake_Reset();

    (void) ZephyrInitFake_RunAPPLICATION();

    POINTERS_EQUAL(&SolidSyslogZephyrMutexErrorSource, ZephyrLoggerApplicationErrorFake_FirstSource());
    LONGS_EQUAL(SOLIDSYSLOG_CAT_POOL_EXHAUSTED, ZephyrLoggerApplicationErrorFake_FirstCategory());
    for (auto& mutex : held)
    {
        SolidSyslogZephyrMutex_Destroy(mutex);
    }
}

// The handler an application installs in main is in place by the first send.
TEST(SolidSyslogZephyrLoggerTcpOnly, ATransportTheBuildLeftOutFromTheStartIsReportedAtTheFirstSend)
{
    SolidSyslogZephyrLogger_Destroy();
    NameTheCollectorAndCapture();
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_UDP);
    (void) ZephyrInitFake_RunAPPLICATION();
    ErrorHandlerFake_Install(nullptr);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrLoggerErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT
    );
}

// The port the application answered with was for the transport it asked for.
TEST(SolidSyslogZephyrLoggerTcpOnly, KconfigsTransportUsedForOneTheBuildLeftOutGoesToKconfigsPort)
{
    NameTheCollectorAndCapture();
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_UDP);
    ZephyrLoggerApplicationFake_SetPort(7514U);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(net_htons(CONFIG_SOLIDSYSLOG_LOGGER_TCP_PORT), ZephyrSocketFake_LastConnectAddress()->sin_port);
}

TEST(SolidSyslogZephyrLoggerTcpOnly, ATransportThatIsNoneOfThemIsReportedAndKconfigsIsUsed)
{
    NameTheCollectorAndCapture();
    ErrorHandlerFake_Install(nullptr);
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrLoggerErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT
    );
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
    ZephyrLoggerApplicationFake_SetHost("collector.test");
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    CALLED_FAKE(ZephyrSocketFake_SendAll, NEVER);

    ZephyrLoggerApplicationFake_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
}

// With no collector named the logger holds the first record, and the buffer
// fills behind it.
TEST(SolidSyslogZephyrLoggerTcpOnly, TheLoggerHaltsWhenTheBufferFillsBehindAHeldRecordAndKconfigChoosesHalt)
{
    ZephyrLoggerApplicationFake_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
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
    ZephyrLoggerApplicationFake_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
    ZephyrMutexFake_Reset();

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);

    CALLED_FAKE(ZephyrMutexFake_Lock, ONCE);
}
