#include "CppUTest/TestHarness.h"
#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogNullChannel.h"
#include "SolidSyslogPrival.h"

TEST_GROUP(SolidSyslogNullChannel)
{
};

TEST(SolidSyslogNullChannel, AnEventLoggedThroughItIsDropped)
{
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", "msg"};

    SolidSyslogChannel_Log(SolidSyslogNullChannel_Get(), &message);
}

TEST(SolidSyslogNullChannel, ItHasNoIdentityCallbacks)
{
    POINTERS_EQUAL(nullptr, SolidSyslogNullChannel_Get()->GetAppName);
    POINTERS_EQUAL(nullptr, SolidSyslogNullChannel_Get()->GetProcessId);
}
