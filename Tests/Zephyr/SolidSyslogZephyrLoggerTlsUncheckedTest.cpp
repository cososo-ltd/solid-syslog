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
#include "ZephyrLoggerApplicationFake.h"
#include "ZephyrMutexFake.h"
#include "ZephyrSocketFake.h"

// The build this suite is of: TLS alone, opting out of the peer name check.
// Zephyr runs it before main.
extern "C" int ZephyrInitFake_RunAPPLICATION(void);

// clang-format off
TEST_GROUP(SolidSyslogZephyrLoggerTlsUnchecked)
{
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", "text"};

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrMutexFake_Reset();
        ZephyrClockFake_Reset();
        ZephyrKernelFake_Reset();
        ZephyrLoggerApplicationFake_Reset();
        ZephyrLoggerApplicationFake_SetHost("collector.test");
        (void) ZephyrInitFake_RunAPPLICATION();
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

TEST(SolidSyslogZephyrLoggerTlsUnchecked, TheSocketIsToldToCheckNoNameWhenKconfigOptsOut)
{
    LogAndService();

    CHECK_TRUE(ZephyrSocketFake_SetSockOptWasCalled(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
    POINTERS_EQUAL(nullptr, ZephyrSocketFake_SetSockOptPointer(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
}
