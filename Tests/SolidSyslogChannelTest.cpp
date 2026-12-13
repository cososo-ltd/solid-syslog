#include <cstring>
#include <string>

#include "CppUTest/TestHarness.h"
#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogSdElement.h"
#include "SolidSyslogSdValue.h"
#include "SolidSyslogStructuredDataDefinition.h"
#include "SolidSyslogTunables.h"

/* A channel that keeps what it was asked to carry. The texts are the
 * caller's only until Submit returns, so they are copied. */
struct ChannelSpy
{
    struct SolidSyslogChannel Base = {};
    int SubmitCount = 0;
    struct SolidSyslogRequest Request = {};
    std::string MessageId;
    std::string Msg;
    std::string AppName;
    std::string ProcessId;
    std::string Sd;
};

static std::string CopyOf(const struct SolidSyslogRequestText& text)
{
    return (text.Bytes == nullptr) ? std::string() : std::string(text.Bytes, text.Length);
}

static void ChannelSpy_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request)
{
    auto* spy = reinterpret_cast<struct ChannelSpy*>(base);
    spy->SubmitCount++;
    spy->Request = *request;
    spy->MessageId = CopyOf(request->MessageId);
    spy->Msg = CopyOf(request->Msg);
    spy->AppName = CopyOf(request->AppName);
    spy->ProcessId = CopyOf(request->ProcessId);
    spy->Sd = CopyOf(request->Sd);
}

// cppcheck-suppress constParameterCallback -- the signature is SolidSyslogHeaderFieldFunction's.
static void WriteContextAsField(struct SolidSyslogHeaderField* field, void* context)
{
    const char* value = static_cast<const char*>(context);
    SolidSyslogHeaderField_PrintUsAscii(field, value, strlen(value));
}

static int callersSdFormatCount;

static void CallersSdFormat(struct SolidSyslogStructuredData* /* self */, struct SolidSyslogSdElement* element)
{
    callersSdFormatCount++;
    SolidSyslogSdElement_Begin(element, "mine", 0U);
    SolidSyslogSdValue_String(SolidSyslogSdElement_Param(element, "k"), "v");
    SolidSyslogSdElement_End(element);
}

static struct SolidSyslogStructuredData callersSd = {CallersSdFormat};

static char callersApp[] = "CallersApp";
static char callersId[] = "CallersId";

TEST_GROUP(SolidSyslogChannel)
{
    struct ChannelSpy spy;
    struct SolidSyslogChannel* channel;
    struct SolidSyslogMessage message;

    void setup() override
    {
        spy = {};
        callersSdFormatCount = 0;
        spy.Base.Submit = ChannelSpy_Submit;
        channel = &spy.Base;
        message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, nullptr, nullptr};
    }
};

TEST(SolidSyslogChannel, LogSubmitsOneRequestWithTheMessagesFacilityAndSeverity)
{
    message.Facility = SOLIDSYSLOG_FACILITY_NEWS;
    message.Severity = SOLIDSYSLOG_SEVERITY_CRITICAL;

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(1, spy.SubmitCount);
    LONGS_EQUAL(SOLIDSYSLOG_FACILITY_NEWS, spy.Request.Facility);
    LONGS_EQUAL(SOLIDSYSLOG_SEVERITY_CRITICAL, spy.Request.Severity);
}

TEST(SolidSyslogChannel, TheRequestCarriesTheMessagesMsgIdAndMsg)
{
    message.MessageId = "ID47";
    message.Msg = "hello world";

    SolidSyslogChannel_Log(channel, &message);

    STRCMP_EQUAL("ID47", spy.MessageId.c_str());
    STRCMP_EQUAL("hello world", spy.Msg.c_str());
}

TEST(SolidSyslogChannel, MsgIdIsMeasuredNoFurtherThanItsFieldWidth)
{
    std::string longId(40, 'm');
    message.MessageId = longId.c_str();

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(32, spy.Request.MessageId.Length);
}

TEST(SolidSyslogChannel, MsgIsMeasuredNoFurtherThanARecordAndABom)
{
    std::string longMsg(SOLIDSYSLOG_MAX_MESSAGE_SIZE + 10U, 'x');
    message.Msg = longMsg.c_str();

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(SOLIDSYSLOG_MAX_MESSAGE_SIZE + 3U, spy.Request.Msg.Length);
}

TEST(SolidSyslogChannel, AppNameIsWrittenByTheChannelsCallback)
{
    spy.Base.GetAppName = WriteContextAsField;
    spy.Base.GetAppNameContext = callersApp;

    SolidSyslogChannel_Log(channel, &message);

    STRCMP_EQUAL("CallersApp", spy.AppName.c_str());
}

TEST(SolidSyslogChannel, AChannelWithNoAppNameCallbackSendsNone)
{
    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(0, spy.Request.AppName.Length);
}

TEST(SolidSyslogChannel, ProcessIdIsWrittenByTheChannelsCallback)
{
    spy.Base.GetProcessId = WriteContextAsField;
    spy.Base.GetProcessIdContext = callersId;

    SolidSyslogChannel_Log(channel, &message);

    STRCMP_EQUAL("CallersId", spy.ProcessId.c_str());
}

TEST(SolidSyslogChannel, ANullMessageSubmitsNothing)
{
    SolidSyslogChannel_Log(channel, nullptr);

    LONGS_EQUAL(0, spy.SubmitCount);
}

TEST(SolidSyslogChannel, ANullChannelIsIgnored)
{
    SolidSyslogChannel_Log(nullptr, &message);

    LONGS_EQUAL(0, spy.SubmitCount);
}

TEST(SolidSyslogChannel, LogWithSdSendsTheCallersElementsAsText)
{
    struct SolidSyslogStructuredData* sd[] = {&callersSd};

    SolidSyslogChannel_LogWithSd(channel, &message, sd, 1);

    STRCMP_EQUAL("[mine k=\"v\"]", spy.Sd.c_str());
}

TEST(SolidSyslogChannel, LogWithSdSkipsAnAbsentElement)
{
    struct SolidSyslogStructuredData* sd[] = {nullptr, &callersSd};

    SolidSyslogChannel_LogWithSd(channel, &message, sd, 2);

    STRCMP_EQUAL("[mine k=\"v\"]", spy.Sd.c_str());
}

TEST(SolidSyslogChannel, LogWithSdAndANullChannelFormatsNoStructuredData)
{
    struct SolidSyslogStructuredData* sd[] = {&callersSd};

    SolidSyslogChannel_LogWithSd(nullptr, &message, sd, 1);

    LONGS_EQUAL(0, callersSdFormatCount);
}

TEST(SolidSyslogChannel, LogWithSdAndANullMessageFormatsNoStructuredData)
{
    struct SolidSyslogStructuredData* sd[] = {&callersSd};

    SolidSyslogChannel_LogWithSd(channel, nullptr, sd, 1);

    LONGS_EQUAL(0, callersSdFormatCount);
}

TEST(SolidSyslogChannel, LogWithSdAndNoArraySendsTheMessageWithoutStructuredData)
{
    SolidSyslogChannel_LogWithSd(channel, &message, nullptr, 1);

    LONGS_EQUAL(1, spy.SubmitCount);
    LONGS_EQUAL(0, spy.Request.Sd.Length);
}
