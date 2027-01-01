#include <stdint.h>

#include "CppUTest/TestHarness.h"

#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogStreamOpenHealth.h"
#include "TestUtils.h"

using namespace CososoTesting;

namespace
{
const struct SolidSyslogErrorSource TestStreamSource = {"TestStream", nullptr};

constexpr uint16_t TEST_CATEGORY = 7;
constexpr int32_t TEST_DETAIL = 3;
constexpr int32_t OTHER_DETAIL = 4;
constexpr int32_t LAST_DETAIL_THE_RUN_HOLDS = 31;
constexpr int32_t FIRST_DETAIL_PAST_THE_RUN = 32;
constexpr int32_t NEGATIVE_DETAIL = -1;
constexpr int32_t TEST_ERRNO = 111;
constexpr int32_t OTHER_ERRNO = 110;
} // namespace

// clang-format off
TEST_GROUP(SolidSyslogStreamOpenHealth)
{
    struct SolidSyslogStreamOpenHealth health = {};

    void setup() override
    {
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslog_SetErrorHandler(nullptr, nullptr);
    }

    void reportFailure(enum SolidSyslogSeverity severity, int32_t detail)
    {
        SolidSyslogStreamOpenHealth_ReportFailure(&health, &TestStreamSource, severity, TEST_CATEGORY, detail);
    }

    void reportFailureWithErrno(int32_t detail, int32_t nativeErrno)
    {
        SolidSyslogStreamOpenHealth_ReportFailureWithNativeCode(
            &health, &TestStreamSource, SOLIDSYSLOG_SEVERITY_WARNING, TEST_CATEGORY, detail, nativeErrno
        );
    }
};

// clang-format on

TEST(SolidSyslogStreamOpenHealth, FirstFailureIsReportedAsGiven)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);

    CHECK_ERROR_REPORTED_ONCE(SOLIDSYSLOG_SEVERITY_WARNING, &TestStreamSource, TEST_CATEGORY, TEST_DETAIL);
}

TEST(SolidSyslogStreamOpenHealth, RepeatOfTheSameDetailIsNotReportedAgain)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogStreamOpenHealth, ADifferentDetailIsReportedWithItsOwnSeverity)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);
    reportFailure(SOLIDSYSLOG_SEVERITY_ERROR, OTHER_DETAIL);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
    CHECK_ERROR_EVENT(SOLIDSYSLOG_SEVERITY_ERROR, &TestStreamSource, TEST_CATEGORY, OTHER_DETAIL);
}

TEST(SolidSyslogStreamOpenHealth, ADetailReportedEarlierInTheRunIsNotReportedAgainAfterAnother)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, OTHER_DETAIL);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogStreamOpenHealth, TheLastDetailTheRunCanHoldIsReportedOnce)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, LAST_DETAIL_THE_RUN_HOLDS);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, LAST_DETAIL_THE_RUN_HOLDS);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogStreamOpenHealth, ADetailPastTheLastTheRunCanHoldIsReportedEveryTime)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, FIRST_DETAIL_PAST_THE_RUN);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, FIRST_DETAIL_PAST_THE_RUN);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogStreamOpenHealth, ANegativeDetailIsReportedEveryTime)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, NEGATIVE_DETAIL);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, NEGATIVE_DETAIL);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogStreamOpenHealth, ASuccessfulOpenReArmsTheSameDetail)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);
    SolidSyslogStreamOpenHealth_Opened(&health);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogStreamOpenHealth, ASuccessfulOpenReArmsEveryDetailOfTheRun)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, OTHER_DETAIL);
    SolidSyslogStreamOpenHealth_Opened(&health);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, OTHER_DETAIL);

    CALLED_FAKE(ErrorHandlerFake_Handle, 4);
}

TEST(SolidSyslogStreamOpenHealth, AnOpenAbandonedAboveCarriesTheRunOn)
{
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);
    SolidSyslogStreamOpenHealth_Opened(&health);
    SolidSyslogStreamOpenHealth_Abandoned(&health);
    reportFailure(SOLIDSYSLOG_SEVERITY_WARNING, TEST_DETAIL);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogStreamOpenHealth, FirstFailureWithANativeCodeCarriesIt)
{
    reportFailureWithErrno(TEST_DETAIL, TEST_ERRNO);

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &TestStreamSource,
        TEST_CATEGORY,
        TEST_DETAIL,
        TEST_ERRNO
    );
}

TEST(SolidSyslogStreamOpenHealth, ANewNativeCodeBehindTheSameDetailIsNotReportedAgain)
{
    reportFailureWithErrno(TEST_DETAIL, TEST_ERRNO);
    reportFailureWithErrno(TEST_DETAIL, OTHER_ERRNO);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}
