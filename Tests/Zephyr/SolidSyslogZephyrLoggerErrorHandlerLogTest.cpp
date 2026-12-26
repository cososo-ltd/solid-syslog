#include "CppUTest/TestHarness.h"

#include <cstdint>

#include <zephyr/logging/log.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"
#include "ZephyrLogFake.h"

extern "C"
{
#include "SolidSyslogZephyrLoggerPrivate.h"
}

static const int32_t TEST_DETAIL = 2;
static const int32_t TEST_NATIVE_CODE = -113;
static const uint16_t TEST_UNNAMED_CATEGORY = 0x7FFFU;
static const char* const TEST_LINE = "TestSource: BAD_CONFIG (1) TEST_DETAIL (2)";
static const char* const TEST_LINE_WITH_NATIVE_CODE = "TestSource: BAD_CONFIG (1) TEST_DETAIL (2), native -113";

static const char* NameTestDetail(int32_t detail)
{
    return (detail == TEST_DETAIL) ? "TEST_DETAIL" : nullptr;
}

static const struct SolidSyslogErrorSource TEST_SOURCE = {"TestSource", NameTestDetail};

// clang-format off
TEST_GROUP(SolidSyslogZephyrLoggerErrorHandlerLog)
{
    void setup() override
    {
        ZephyrLogFake_Reset();
        SolidSyslogZephyrLoggerErrorHandler_Install();
    }

    void teardown() override
    {
        SolidSyslog_SetErrorHandler(nullptr, nullptr);
    }

    static void Report(enum SolidSyslogSeverity severity)
    {
        SolidSyslog_Error(severity, &TEST_SOURCE, SOLIDSYSLOG_CAT_BAD_CONFIG, TEST_DETAIL);
    }

    static void ReportWithNativeCode(enum SolidSyslogSeverity severity)
    {
        SolidSyslog_ErrorWithNativeCode(severity, &TEST_SOURCE, SOLIDSYSLOG_CAT_BAD_CONFIG, TEST_DETAIL, TEST_NATIVE_CODE);
    }
};

// clang-format on

#define CHECK_LEVEL_FOR(level, severity)                                    \
    {                                                                       \
        Report(severity);                                                   \
        LONGS_EQUAL(level, ZephyrLogFake_LastLevel());                      \
        STRCMP_EQUAL(TEST_LINE, ZephyrLogFake_LastText());                  \
        ReportWithNativeCode(severity);                                     \
        LONGS_EQUAL(level, ZephyrLogFake_LastLevel());                      \
        STRCMP_EQUAL(TEST_LINE_WITH_NATIVE_CODE, ZephyrLogFake_LastText()); \
    }

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, AFaultIsOneLineInZephyrsLog)
{
    Report(SOLIDSYSLOG_SEVERITY_ERROR);

    LONGS_EQUAL(1, ZephyrLogFake_WriteCount());
}

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, AnErrorAndAnythingWorseIsLoggedAsAnError)
{
    CHECK_LEVEL_FOR(LOG_LEVEL_ERR, SOLIDSYSLOG_SEVERITY_ERROR);
    CHECK_LEVEL_FOR(LOG_LEVEL_ERR, SOLIDSYSLOG_SEVERITY_CRITICAL);
    CHECK_LEVEL_FOR(LOG_LEVEL_ERR, SOLIDSYSLOG_SEVERITY_ALERT);
    CHECK_LEVEL_FOR(LOG_LEVEL_ERR, SOLIDSYSLOG_SEVERITY_EMERGENCY);
}

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, AWarningIsLoggedAsAWarning)
{
    CHECK_LEVEL_FOR(LOG_LEVEL_WRN, SOLIDSYSLOG_SEVERITY_WARNING);
}

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, ANoticeAndAnInformationalAreLoggedAsInformation)
{
    CHECK_LEVEL_FOR(LOG_LEVEL_INF, SOLIDSYSLOG_SEVERITY_NOTICE);
    CHECK_LEVEL_FOR(LOG_LEVEL_INF, SOLIDSYSLOG_SEVERITY_INFORMATIONAL);
}

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, ADebugIsLoggedAsDebug)
{
    CHECK_LEVEL_FOR(LOG_LEVEL_DBG, SOLIDSYSLOG_SEVERITY_DEBUG);
}

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, TheLineNamesTheSourceTheCategoryAndTheDetailWithTheirNumbers)
{
    Report(SOLIDSYSLOG_SEVERITY_ERROR);

    STRCMP_EQUAL(TEST_LINE, ZephyrLogFake_LastText());
}

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, ANativeCodeIsAtTheEndOfTheLine)
{
    ReportWithNativeCode(SOLIDSYSLOG_SEVERITY_ERROR);

    STRCMP_EQUAL(TEST_LINE_WITH_NATIVE_CODE, ZephyrLogFake_LastText());
}

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, ACategoryOrADetailWithNoNameIsItsNumberAlone)
{
    SolidSyslog_Error(SOLIDSYSLOG_SEVERITY_ERROR, &TEST_SOURCE, TEST_UNNAMED_CATEGORY, TEST_DETAIL + 1);

    STRCMP_EQUAL("TestSource: ? (32767) ? (3)", ZephyrLogFake_LastText());
}

TEST(SolidSyslogZephyrLoggerErrorHandlerLog, AFaultWithNoSourceIsStillLogged)
{
    SolidSyslog_Error(SOLIDSYSLOG_SEVERITY_ERROR, nullptr, SOLIDSYSLOG_CAT_BAD_CONFIG, TEST_DETAIL);

    STRCMP_EQUAL("?: BAD_CONFIG (1) ? (2)", ZephyrLogFake_LastText());
}
