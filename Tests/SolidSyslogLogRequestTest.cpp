#include <string>

#include "CppUTest/TestHarness.h"
#include "ErrorHandlerFake.h"
#include "SenderFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogCaptureState.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogErrors.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogPassthroughBuffer.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"
#include "StringFake.h"
#include "SyslogFieldParser.h"
#include "TestUtils.h"

using namespace CososoTesting;

static enum SolidSyslogCaptureState captureState;

static enum SolidSyslogCaptureState LogRequestTestCapture(void* /* context */)
{
    return captureState;
}

// clang-format off
TEST_GROUP(SolidSyslogLogRequest)
{
    struct SolidSyslogSender* sender;
    struct SolidSyslogBuffer* buffer;
    struct SolidSyslog* solidSyslog;
    struct SolidSyslogRequest request;

    void setup() override
    {
        sender = SenderFake_Create();
        buffer = SolidSyslogPassthroughBuffer_Create(sender);
        StringFake_Reset();
        captureState = SOLIDSYSLOG_CAPTURE_ON;
        struct SolidSyslogConfig config = {};
        config.Buffer = buffer;
        config.Sender = sender;
        config.Store = SolidSyslogNullStore_Get();
        config.GetAppName = StringFake_GetAppName;
        config.GetCaptureState = LogRequestTestCapture;
        solidSyslog = SolidSyslog_Create(&config);
        request = {};
        request.Facility = SOLIDSYSLOG_FACILITY_LOCAL0;
        request.Severity = SOLIDSYSLOG_SEVERITY_INFORMATIONAL;
    }

    void teardown() override
    {
        SolidSyslog_Destroy(solidSyslog);
        SolidSyslogPassthroughBuffer_Destroy(buffer);
        SenderFake_Destroy(sender);
    }
};
// clang-format on

TEST(SolidSyslogLogRequest, TheRecordIsMadeFromTheRequestAndWrittenToTheBuffer)
{
    StringFake_SetAppName("LoggersApp");
    request.AppName = {"CallersApp", 10};

    SolidSyslog_LogRequest(solidSyslog, &request);

    CALLED_FAKE_ON(SenderFake_Send, sender, ONCE);
    STRCMP_EQUAL("CallersApp", SyslogField(SenderFake_LastBufferAsString(sender), SYSLOG_FIELD_APP_NAME).c_str());
}

TEST(SolidSyslogLogRequest, ANullHandleIsReported)
{
    ErrorHandlerFake_Install(nullptr);

    SolidSyslog_LogRequest(nullptr, &request);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_ERROR_LOG_NULL_HANDLE
    );
}

TEST(SolidSyslogLogRequest, ANullRequestIsReported)
{
    ErrorHandlerFake_Install(nullptr);

    SolidSyslog_LogRequest(solidSyslog, nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_ERROR_LOG_NULL_REQUEST
    );
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogLogRequest, ADeviceThatCapturesNothingDropsTheRequest)
{
    captureState = SOLIDSYSLOG_CAPTURE_OFF;

    SolidSyslog_LogRequest(solidSyslog, &request);

    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}
