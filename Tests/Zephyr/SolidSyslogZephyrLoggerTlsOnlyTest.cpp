#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

#include "ErrorHandlerFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrLogger.h"
#include "ZephyrClockFake.h"
#include "ZephyrKernelFake.h"
#include "ZephyrLoggerApplicationFake.h"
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

TEST(SolidSyslogZephyrLoggerTlsOnly, ARecordLeavesOverATlsSocket)
{
    LogAndService();

    LONGS_EQUAL(NET_IPPROTO_TLS_1_2, ZephyrSocketFake_LastSocketProtocol());
    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
}

TEST(SolidSyslogZephyrLoggerTlsOnly, TheSocketIsGivenTheTrustAnchorsTagKconfigNamesAndNoOther)
{
    const sec_tag_t expected[] = {41};

    LogAndService();

    LONGS_EQUAL(sizeof(expected), ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST));
    MEMCMP_EQUAL(expected, ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST), sizeof(expected));
}

TEST(SolidSyslogZephyrLoggerTlsOnly, TheRecordGoesToTheTlsPortKconfigNames)
{
    LogAndService();

    LONGS_EQUAL(net_htons(6515), ZephyrSocketFake_LastConnectAddress()->sin_port);
}

TEST(SolidSyslogZephyrLoggerTlsOnly, TheRecordGoesToThePortTheApplicationAnswers)
{
    ZephyrLoggerApplicationFake_SetPort(7515U);

    LogAndService();

    LONGS_EQUAL(net_htons(7515), ZephyrSocketFake_LastConnectAddress()->sin_port);
}

TEST(SolidSyslogZephyrLoggerTlsOnly, ThePeerMustBeNamedAsTheCollectorIsWhenKconfigNamesNoPeer)
{
    LogAndService();

    STRCMP_EQUAL(
        "collector.test",
        static_cast<const char*>(ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME))
    );
}

TEST(SolidSyslogZephyrLoggerTlsOnly, ACollectorNamedAgainIsThePeerNameOfTheNextConnection)
{
    LogAndService();

    ZephyrLoggerApplicationFake_SetHost("other.test");
    LogAndService();

    STRCMP_EQUAL(
        "other.test",
        static_cast<const char*>(ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME))
    );
}
