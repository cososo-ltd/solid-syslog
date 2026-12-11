#include <cstring>
#include <string>

#include "CppUTest/TestHarness.h"
#include "SolidSyslogFormatter.h"
#include "SolidSyslogMessageFormatter.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogSdElement.h"
#include "SolidSyslogStructuredDataDefinition.h"
#include "SolidSyslogTimestamp.h"
#include "SolidSyslogTunables.h"
#include "StringFake.h"
#include "SyslogFieldParser.h"

static const char CALLERS_SD[] = "[mine k=\"v\"]";

static void LoggersSdFormat(struct SolidSyslogStructuredData* /* self */, struct SolidSyslogSdElement* element)
{
    SolidSyslogSdElement_Begin(element, "loggers", 0U);
    SolidSyslogSdElement_End(element);
}

static struct SolidSyslogStructuredData loggersSd = {LoggersSdFormat};

static void RequestTestClock(struct SolidSyslogTimestamp* timestamp)
{
    *timestamp = {2009, 3, 23, 0, 0, 0, 0, 0};
}

TEST_GROUP(SolidSyslogMessageFormatterRequest)
{
    SolidSyslogFormatterStorage storage[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_MESSAGE_SIZE)];
    struct SolidSyslogFormatter* formatter;
    struct SolidSyslogRequest request;
    struct SolidSyslogMessageFormatterContext context;

    void setup() override
    {
        formatter = SolidSyslogFormatter_Create(storage, SOLIDSYSLOG_MAX_MESSAGE_SIZE);
        StringFake_Reset();
        context = {
            RequestTestClock,
            StringFake_GetHostname,
            nullptr,
            StringFake_GetAppName,
            nullptr,
            StringFake_GetProcessId,
            nullptr,
            nullptr,
            0
        };
        request = {};
        request.Facility = SOLIDSYSLOG_FACILITY_LOCAL0;
        request.Severity = SOLIDSYSLOG_SEVERITY_INFORMATIONAL;
    }

    void format()
    {
        SolidSyslogMessageFormatter_FormatRequest(formatter, &request, &context);
    }

    [[nodiscard]] bool endsAfterStructuredData() const
    {
        std::string record = SolidSyslogFormatter_AsFormattedBuffer(formatter);
        return record.compare(record.size() - 2, 2, " -") == 0;
    }

    [[nodiscard]] std::string field(int index) const
    {
        return SyslogField(SolidSyslogFormatter_AsFormattedBuffer(formatter), index);
    }
};

TEST(SolidSyslogMessageFormatterRequest, AppNameIsTheRequests)
{
    StringFake_SetAppName("LoggersApp");
    request.AppName = {"CallersApp", 10};

    format();

    STRCMP_EQUAL("CallersApp", field(SYSLOG_FIELD_APP_NAME).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, AbsentAppNameIsNilvalue)
{
    StringFake_SetAppName("LoggersApp");

    format();

    STRCMP_EQUAL("-", field(SYSLOG_FIELD_APP_NAME).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, AppNameIsCutAtTheFieldWidth)
{
    std::string longName(49, 'a');
    request.AppName = {longName.c_str(), longName.size()};

    format();

    STRCMP_EQUAL(std::string(48, 'a').c_str(), field(SYSLOG_FIELD_APP_NAME).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, ATextWithNoBytesIsAbsentWhateverItsLength)
{
    request.AppName = {nullptr, 4};

    format();

    STRCMP_EQUAL("-", field(SYSLOG_FIELD_APP_NAME).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, ProcessIdIsTheRequestsCutAtTheFieldWidth)
{
    StringFake_SetProcessId("LoggersId");
    std::string longId(129, 'p');
    request.ProcessId = {longId.c_str(), longId.size()};

    format();

    STRCMP_EQUAL(std::string(128, 'p').c_str(), field(SYSLOG_FIELD_PROCID).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, MsgIdIsTheRequestsCutAtTheFieldWidth)
{
    std::string longId(33, 'm');
    request.MessageId = {longId.c_str(), longId.size()};

    format();

    STRCMP_EQUAL(std::string(32, 'm').c_str(), field(SYSLOG_FIELD_MSGID).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, NoStructuredDataIsNilvalue)
{
    format();

    STRCMP_EQUAL("-", field(SYSLOG_FIELD_SDATA).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, TheRequestsStructuredDataIsWritten)
{
    request.Sd = {CALLERS_SD, strlen(CALLERS_SD)};

    format();

    STRCMP_EQUAL(CALLERS_SD, field(SYSLOG_FIELD_SDATA).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, TheRequestsStructuredDataFollowsTheLoggers)
{
    struct SolidSyslogStructuredData* sd[] = {&loggersSd};
    context.Sd = sd;
    context.SdCount = 1;
    request.Sd = {CALLERS_SD, strlen(CALLERS_SD)};

    format();

    STRCMP_EQUAL("[loggers][mine k=\"v\"]", field(SYSLOG_FIELD_SDATA).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, ARequestsStructuredDataTooLongForTheRecordLeavesTheLoggersWhole)
{
    struct SolidSyslogStructuredData* sd[] = {&loggersSd};
    context.Sd = sd;
    context.SdCount = 1;
    std::string tooLong = "[mine k=\"" + std::string(SOLIDSYSLOG_MAX_MESSAGE_SIZE, 'a') + "\"]";
    request.Sd = {tooLong.c_str(), tooLong.size()};

    format();

    std::string record = SolidSyslogFormatter_AsFormattedBuffer(formatter);
    CHECK_TRUE(record.find(" [loggers][mine k=\"aaa") != std::string::npos);
    CHECK_TRUE(record.size() < SOLIDSYSLOG_MAX_MESSAGE_SIZE);
}

TEST(SolidSyslogMessageFormatterRequest, MsgIsTheRequestsBehindABom)
{
    request.Msg = {"hello world, and more", 11};

    format();

    STRCMP_EQUAL("hello world", SyslogMsg(SolidSyslogFormatter_AsFormattedBuffer(formatter)).c_str());
    CHECK_TRUE(SyslogMsgHasBom(SolidSyslogFormatter_AsFormattedBuffer(formatter)));
}

TEST(SolidSyslogMessageFormatterRequest, AbsentMsgAddsNothing)
{
    format();

    CHECK_TRUE(endsAfterStructuredData());
}

TEST(SolidSyslogMessageFormatterRequest, TheCallersOwnBomIsNotRepeated)
{
    request.Msg = {"\xEF\xBB\xBFhi", 5};

    format();

    STRCMP_EQUAL("hi", SyslogMsg(SolidSyslogFormatter_AsFormattedBuffer(formatter)).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, AMsgThatIsOnlyABomAddsNothing)
{
    request.Msg = {"\xEF\xBB\xBF", 3};

    format();

    CHECK_TRUE(endsAfterStructuredData());
}

TEST(SolidSyslogMessageFormatterRequest, ABomIsNotLookedForBeyondTheMsgsLength)
{
    request.Msg = {"\xEF\xBB\xBF", 2};

    format();

    STRCMP_EQUAL("\xEF\xBF\xBD\xEF\xBF\xBD", SyslogMsg(SolidSyslogFormatter_AsFormattedBuffer(formatter)).c_str());
}

/* Only the BOM itself is stripped: a message whose first character merely
 * shares bytes with it keeps that character. */
TEST(SolidSyslogMessageFormatterRequest, AMsgWhoseSecondByteIsNotTheBomsKeepsItsStart)
{
    request.Msg = {"\xEF\xBA\xBFx", 4};

    format();

    STRCMP_EQUAL("\xEF\xBA\xBFx", SyslogMsg(SolidSyslogFormatter_AsFormattedBuffer(formatter)).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, AMsgWhoseThirdByteIsNotTheBomsKeepsItsStart)
{
    request.Msg = {"\xEF\xBB\xBEx", 4};

    format();

    STRCMP_EQUAL("\xEF\xBB\xBEx", SyslogMsg(SolidSyslogFormatter_AsFormattedBuffer(formatter)).c_str());
}

TEST(SolidSyslogMessageFormatterRequest, AMsgThatStartsWithANulAddsNothing)
{
    request.Msg = {"\0hidden", 7};

    format();

    CHECK_TRUE(endsAfterStructuredData());
}

TEST(SolidSyslogMessageFormatterRequest, AMsgWithNoBytesAddsNothingWhateverItsLength)
{
    request.Msg = {nullptr, 5};

    format();

    CHECK_TRUE(endsAfterStructuredData());
}

TEST(SolidSyslogMessageFormatterRequest, PrivalIsTheRequests)
{
    request.Facility = SOLIDSYSLOG_FACILITY_NEWS;
    request.Severity = SOLIDSYSLOG_SEVERITY_CRITICAL;

    format();

    STRNCMP_EQUAL("<58>1", field(SYSLOG_FIELD_HEADER).c_str(), 5);
}

TEST(SolidSyslogMessageFormatterRequest, TimestampAndHostnameAreTheLoggers)
{
    StringFake_SetHostname("LoggersHost");

    format();

    STRCMP_EQUAL("2009-03-23T00:00:00.000000Z", field(SYSLOG_FIELD_TIMESTAMP).c_str());
    STRCMP_EQUAL("LoggersHost", field(SYSLOG_FIELD_HOSTNAME).c_str());
}
