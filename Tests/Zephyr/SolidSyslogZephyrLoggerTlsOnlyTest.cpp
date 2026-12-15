#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>

#include "ErrorHandlerFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrLogger.h"
#include "ZephyrClockFake.h"
#include "ZephyrKernelFake.h"
#include "ZephyrMutexFake.h"
#include "ZephyrSocketFake.h"

// The build this suite is of: TLS alone, the trust anchors under one tag and
// no client's, and no peer name in Kconfig.
// Zephyr runs it before main.
extern "C" int ZephyrInitFake_RunAPPLICATION(void);

// clang-format off
TEST_GROUP(SolidSyslogZephyrLoggerTlsOnly)
{
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", "text"};

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrMutexFake_Reset();
        ZephyrClockFake_Reset();
        ZephyrKernelFake_Reset();
        (void) ZephyrInitFake_RunAPPLICATION();
        SolidSyslogZephyrLogger_SetHost("collector.test");
    }

    void teardown() override
    {
        SolidSyslogZephyrLogger_Destroy();
    }

    void LogAndService()
    {
        SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
        while (SolidSyslog_Service(SolidSyslogZephyrLogger_Get()) == SOLIDSYSLOG_SERVICE_READY)
        {
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrLoggerTlsOnly, ARecordLeavesOverATlsSocket)
{
    LogAndService();

    LONGS_EQUAL(NET_IPPROTO_TLS_1_2, ZephyrSocketFake_LastSocketProtocol());
    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
}
