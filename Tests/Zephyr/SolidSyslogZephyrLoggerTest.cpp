#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cstdint>
#include <cstring>
#include <string>

#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

#include "ErrorHandlerFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogBufferCategories.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTimeQuality.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrLogger.h"
#include "SolidSyslogZephyrLoggerApplication.h"
#include "SolidSyslogZephyrLoggerErrors.h"
#include "SyslogFieldParser.h"
#include "ZephyrClockFake.h"
#include "ZephyrHostnameFake.h"
#include "ZephyrKernelFake.h"
#include "ZephyrLoggerApplicationFake.h"
#include "ZephyrLoggerApplicationSdFake.h"
#include "ZephyrMutexFake.h"
#include "ZephyrSemFake.h"
#include "ZephyrSocketFake.h"

extern "C"
{
#include "SolidSyslogZephyrLoggerPrivate.h"
}

// The application's own, which the logger finds by name at link.
void SolidSyslogZephyrLogger_GetTimeQuality(struct SolidSyslogTimeQuality* timeQuality)
{
    timeQuality->TzKnown = true;
    timeQuality->IsSynced = true;
    timeQuality->SyncAccuracyMicroseconds = 250U;
}

// Zephyr runs it before main.
extern "C" int ZephyrInitFake_RunAPPLICATION(void);

// The service thread, as the kernel stand-in keeps it.
extern "C" const k_tid_t SolidSyslogZephyrLoggerThread;
extern "C" void (* const ZephyrThreadFake_Entry_SolidSyslogZephyrLoggerThread)(void*, void*, void*);

static unsigned givesBeforeTheJoin;

// What the thread does once the join's caller has woken it.
static void RunTheServiceThreadToItsEnd()
{
    givesBeforeTheJoin = ZephyrSemFake_GiveCallCount();
    ZephyrThreadFake_Entry_SolidSyslogZephyrLoggerThread(nullptr, nullptr, nullptr);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrLogger)
{
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID", "text"};

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrMutexFake_Reset();
        ZephyrClockFake_Reset();
        ZephyrKernelFake_Reset();
        ZephyrSemFake_Reset();
        ZephyrLoggerApplicationFake_Reset();
        ZephyrLoggerApplicationFake_SetHost("collector.test");
        ZephyrLoggerApplicationFake_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
        ZephyrLoggerApplicationSdFake_Reset();
        (void) ZephyrInitFake_RunAPPLICATION();
        ZephyrSemFake_Reset();
    }

    void teardown() override
    {
        SolidSyslogZephyrLogger_Destroy();
    }

    std::string SentField(int index)
    {
        SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
        ServiceUntilIdle();
        std::string record(
            static_cast<const char*>(ZephyrSocketFake_LastSendToPayload()),
            ZephyrSocketFake_LastSendToSize()
        );
        return SyslogField(record.c_str(), index);
    }

    // A message long enough to fill the largest record the build allows.
    static void LogAFullSizeRecord(const char* messageId)
    {
        char longText[SOLIDSYSLOG_MAX_MESSAGE_SIZE + 1U];
        memset(longText, 'x', SOLIDSYSLOG_MAX_MESSAGE_SIZE);
        longText[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = '\0';
        struct SolidSyslogMessage full = {
            SOLIDSYSLOG_FACILITY_LOCAL0,
            SOLIDSYSLOG_SEVERITY_INFORMATIONAL,
            messageId,
            longText
        };
        SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &full);
    }

    static std::string LastSentField(int index)
    {
        std::string record(
            static_cast<const char*>(ZephyrSocketFake_LastSendToPayload()),
            ZephyrSocketFake_LastSendToSize()
        );
        return SyslogField(record.c_str(), index);
    }

    // The logger asks for the application's structured data as it is created.
    static void CreateTheLoggerAgainWithoutTheApplicationsFirstElement()
    {
        SolidSyslogZephyrLogger_Destroy();
        ZephyrLoggerApplicationSdFake_LeaveOut(0U);
        ErrorHandlerFake_Install(nullptr);
        (void) ZephyrInitFake_RunAPPLICATION();
    }

    static void ServiceUntilIdle()
    {
        while (SolidSyslog_Service(SolidSyslogZephyrLogger_Get()) == SOLIDSYSLOG_SERVICE_READY)
        {
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrLogger, NothingLeavesWhileTheApplicationAnswersWithNoHost)
{
    ZephyrLoggerApplicationFake_SetHost("");

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CALLED_FAKE(ZephyrSocketFake_SendTo, NEVER);
}

TEST(SolidSyslogZephyrLogger, AMessageLoggedAfterInitLeavesAsOneDatagram)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CALLED_FAKE(ZephyrSocketFake_SendTo, ONCE);
}

TEST(SolidSyslogZephyrLogger, TheDatagramGoesToTheHostTheApplicationAnswersAndTheUdpPortKconfigNames)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    STRCMP_EQUAL("collector.test", ZephyrSocketFake_LastHost());
    LONGS_EQUAL(net_htons(6514), ZephyrSocketFake_LastSendToAddress()->sin_port);
}

TEST(SolidSyslogZephyrLogger, TheDatagramGoesToThePortTheApplicationAnswers)
{
    ZephyrLoggerApplicationFake_SetPort(7514U);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(net_htons(7514), ZephyrSocketFake_LastSendToAddress()->sin_port);
}

TEST(SolidSyslogZephyrLogger, TheRecordCarriesZephyrsHostname)
{
    ZephyrHostnameFake_SetHostname("device-7");

    STRCMP_EQUAL("device-7", SentField(SYSLOG_FIELD_HOSTNAME).c_str());
}

TEST(SolidSyslogZephyrLogger, TheRecordCarriesTheAppNameKconfigNames)
{
    STRCMP_EQUAL("pump-controller", SentField(SYSLOG_FIELD_APP_NAME).c_str());
}

TEST(SolidSyslogZephyrLogger, TheRecordIsStampedFromZephyrsRealtimeClock)
{
    ZephyrClockFake_SetRealtimeOffset(1237766400, 0);

    STRCMP_EQUAL("2009-03-23T00:00:00", SentField(SYSLOG_FIELD_TIMESTAMP).substr(0, 19).c_str());
}

TEST(SolidSyslogZephyrLogger, TheFirstRecordIsNumberedOne)
{
    CHECK_TRUE(SentField(SYSLOG_FIELD_SDATA).find("sequenceId=\"1\"") != std::string::npos);
}

TEST(SolidSyslogZephyrLogger, TheRecordCarriesZephyrsUptimeInHundredthsOfASecond)
{
    ZephyrKernelFake_SetUptimeMilliseconds(5000);

    CHECK_TRUE(SentField(SYSLOG_FIELD_SDATA).find("sysUpTime=\"500\"") != std::string::npos);
}

TEST(SolidSyslogZephyrLogger, TheBufferHoldsTheNumberOfFullSizeRecordsKconfigNames)
{
    ErrorHandlerFake_Install(nullptr);
    LogAFullSizeRecord("first");
    LogAFullSizeRecord("second");
    LogAFullSizeRecord("third");
    LONGS_EQUAL(0, ErrorHandlerFake_HandleCallCount());

    LogAFullSizeRecord("fourth");

    LONGS_EQUAL(SOLIDSYSLOG_CAT_BUFFER_RECORDS_LOST, ErrorHandlerFake_LastCategory());
}

TEST(SolidSyslogZephyrLogger, AFullBufferRefusesTheNewestRecordWhenKconfigChoosesNewest)
{
    LogAFullSizeRecord("first");
    LogAFullSizeRecord("second");
    LogAFullSizeRecord("third");
    LogAFullSizeRecord("fourth");

    ServiceUntilIdle();

    STRCMP_EQUAL("third", LastSentField(SYSLOG_FIELD_MSGID).c_str());
}

TEST(SolidSyslogZephyrLogger, TheRecordCarriesTheOriginKconfigNames)
{
    std::string sdata = SentField(SYSLOG_FIELD_SDATA);

    CHECK_TRUE(sdata.find("[origin software=\"pump\" enterpriseId=\"32473\"]") != std::string::npos);
}

TEST(SolidSyslogZephyrLogger, TheRecordCarriesTheTimeQualityTheApplicationAnswers)
{
    std::string sdata = SentField(SYSLOG_FIELD_SDATA);

    CHECK_TRUE(sdata.find("[timeQuality tzKnown=\"1\" isSynced=\"1\" syncAccuracy=\"250\"]") != std::string::npos);
}

TEST(SolidSyslogZephyrLogger, NothingIsCapturedOnceTheApplicationAnswersThatCaptureIsOff)
{
    ZephyrLoggerApplicationFake_SetCaptureState(SOLIDSYSLOG_CAPTURE_OFF);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CALLED_FAKE(ZephyrSocketFake_SendTo, NEVER);
}

TEST(SolidSyslogZephyrLogger, ARecordLoggedAfterTheHostChangesGoesToTheNewHost)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    ZephyrLoggerApplicationFake_SetHost("second.test");
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    STRCMP_EQUAL("second.test", ZephyrSocketFake_LastHost());
}

// It may not have its answer as the logger is created, nor a handler for what the answer earns.
TEST(SolidSyslogZephyrLogger, TheApplicationIsNotAskedForItsCollectorUntilARecordIsToBeSent)
{
    CALLED_FAKE(ZephyrLoggerApplicationFake_GetCollector, NEVER);
}

TEST(SolidSyslogZephyrLogger, TheApplicationIsAskedForItsCollectorBeforeTheFirstRecordIsSent)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CALLED_FAKE(ZephyrLoggerApplicationFake_GetCollector, ONCE);
}

TEST(SolidSyslogZephyrLogger, TheCollectorIsNotAskedForAgainWhileItsVersionStands)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CALLED_FAKE(ZephyrLoggerApplicationFake_GetCollector, ONCE);
}

TEST(SolidSyslogZephyrLogger, TheVersionIsAskedForOnceForEachRecordOfferedToTheSender)
{
    unsigned before = ZephyrLoggerApplicationFake_GetCollectorVersionCallCount();

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(before + 1U, ZephyrLoggerApplicationFake_GetCollectorVersionCallCount());
}

TEST(SolidSyslogZephyrLogger, AChangeOfCollectorWaitsForItsVersionToMove)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    ZephyrLoggerApplicationFake_SetHostAtTheSameVersion("second.test");

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    STRCMP_EQUAL("collector.test", ZephyrSocketFake_LastHost());
}

TEST(SolidSyslogZephyrLogger, EverythingAboutTheCollectorChangesTogetherWhenItsVersionMoves)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    ZephyrLoggerApplicationFake_SetHostAtTheSameVersion("second.test");
    ZephyrLoggerApplicationFake_SetPort(7514U);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    STRCMP_EQUAL("second.test", ZephyrSocketFake_LastHost());
    LONGS_EQUAL(net_htons(7514), ZephyrSocketFake_LastSendToAddress()->sin_port);
}

TEST(SolidSyslogZephyrLogger, ARecordWaitingOnACollectorThatCannotBeFoundGoesToTheOneTheApplicationMovesTo)
{
    ZephyrSocketFake_SetLookupReturn(DNS_EAI_FAIL);
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    CALLED_FAKE(ZephyrSocketFake_SendTo, NEVER);

    ZephyrSocketFake_SetLookupReturn(0);
    ZephyrLoggerApplicationFake_SetHost("second.test");
    ServiceUntilIdle();

    // The record, and the library's own reports of the lookup that failed.
    CHECK_TRUE(ZephyrSocketFake_SendToCallCount() > 0U);
    STRCMP_EQUAL("second.test", ZephyrSocketFake_LastHost());
}

TEST(SolidSyslogZephyrLogger, ARecordWaitsWhileNoHostIsKnownAndLeavesOnceOneIs)
{
    ZephyrLoggerApplicationFake_SetHost("");
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();
    CALLED_FAKE(ZephyrSocketFake_SendTo, NEVER);

    ZephyrLoggerApplicationFake_SetHost("late.test");
    ServiceUntilIdle();

    CALLED_FAKE(ZephyrSocketFake_SendTo, ONCE);
    STRCMP_EQUAL("late.test", ZephyrSocketFake_LastHost());
}

TEST(SolidSyslogZephyrLogger, ARecordLeavesOverTheStreamOnceTheApplicationAnswersTcp)
{
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TCP);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
    CALLED_FAKE(ZephyrSocketFake_SendTo, NEVER);
    LONGS_EQUAL(net_htons(6601), ZephyrSocketFake_LastConnectAddress()->sin_port);
}

TEST(SolidSyslogZephyrLogger, ARecordLeavesOverATlsSocketOnceTheApplicationAnswersTls)
{
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TLS);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(NET_IPPROTO_TLS_1_2, ZephyrSocketFake_LastSocketProtocol());
    CHECK_TRUE(ZephyrSocketFake_SendAllCallCount() > 0U);
    LONGS_EQUAL(net_htons(6515), ZephyrSocketFake_LastConnectAddress()->sin_port);
}

TEST(SolidSyslogZephyrLogger, AClientTagInKconfigFollowsTheTrustAnchorsOnTheSocket)
{
    const sec_tag_t expected[] = {41, 42};
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TLS);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(sizeof(expected), ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST));
    MEMCMP_EQUAL(expected, ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST), sizeof(expected));
}

TEST(SolidSyslogZephyrLogger, ThePeerMustBeNamedAsKconfigSaysWhateverTheCollectorIsCalled)
{
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TLS);

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    STRCMP_EQUAL(
        "syslog.example",
        static_cast<const char*>(ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME))
    );
}

TEST(SolidSyslogZephyrLogger, ThePeerMustBeNamedAsTheApplicationAnswersWhereItDoes)
{
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TLS);
    ZephyrLoggerApplicationFake_SetTlsPeerName("given.example");

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    STRCMP_EQUAL(
        "given.example",
        static_cast<const char*>(ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME))
    );
}

TEST(SolidSyslogZephyrLogger, APeerNameWithNoTerminatorIsCutToWhatTheFieldHolds)
{
    ZephyrLoggerApplicationFake_SetTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TLS);
    ZephyrLoggerApplicationFake_FillTlsPeerName('n');

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ServiceUntilIdle();

    LONGS_EQUAL(SOLIDSYSLOG_MAX_HOST_SIZE - 1, ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
}

TEST(SolidSyslogZephyrLogger, ALogGivesTheServiceThreadsSemaphore)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);

    CALLED_FAKE(ZephyrSemFake_Give, ONCE);
}

TEST(SolidSyslogZephyrLogger, TheServiceThreadWaitsForALogWhenNothingIsLeftToDo)
{
    SolidSyslogZephyrLoggerThread_ServiceOnce();

    CALLED_FAKE(ZephyrSemFake_Take, ONCE);
    CHECK_TRUE(ZephyrSemFake_LastTakeWaitedForever());
}

TEST(SolidSyslogZephyrLogger, TheServiceThreadDoesNotWaitWhileThereIsMoreToDo)
{
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);

    SolidSyslogZephyrLoggerThread_ServiceOnce();

    CALLED_FAKE(ZephyrSemFake_Take, NEVER);
}

TEST(SolidSyslogZephyrLogger, TheServiceThreadTriesAgainAfterAPauseWhileARecordWaitsOnTheCollector)
{
    ZephyrLoggerApplicationFake_SetHost("");
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);

    SolidSyslogZephyrLoggerThread_ServiceOnce();

    CALLED_FAKE(ZephyrSemFake_Take, ONCE);
    CHECK_FALSE(ZephyrSemFake_LastTakeWaitedForever());
    LONGS_EQUAL(1000, ZephyrSemFake_LastTakeWaitMilliseconds());
}

// Nothing wakes the thread when the application's answer changes, so it looks again.
TEST(SolidSyslogZephyrLogger, TheServiceThreadTriesAgainAfterAPauseWhileTheApplicationHasNotDecidedWhetherToCapture)
{
    ZephyrLoggerApplicationFake_SetCaptureState(SOLIDSYSLOG_CAPTURE_UNDECIDED);
    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);
    ZephyrSemFake_Reset();

    SolidSyslogZephyrLoggerThread_ServiceOnce();

    CALLED_FAKE(ZephyrSemFake_Take, ONCE);
    CHECK_FALSE(ZephyrSemFake_LastTakeWaitedForever());
    LONGS_EQUAL(1000, ZephyrSemFake_LastTakeWaitMilliseconds());
}

TEST(SolidSyslogZephyrLogger, ARecordLoggedThroughTheChannelLeavesWithTheAppNameKconfigNames)
{
    SolidSyslogChannel_Log(SolidSyslogZephyrLogger_GetChannel(), &message);
    ServiceUntilIdle();

    CALLED_FAKE(ZephyrSocketFake_SendTo, ONCE);
    STRCMP_EQUAL("pump-controller", LastSentField(SYSLOG_FIELD_APP_NAME).c_str());
}

TEST(SolidSyslogZephyrLogger, ALogFormatsInTheSharedScratchUnderALockOfItsOwn)
{
    ZephyrMutexFake_Reset();

    SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);

    CALLED_FAKE(ZephyrMutexFake_Lock, TWICE);
}

TEST(SolidSyslogZephyrLogger, DestroyReleasesEverythingTheLoggerDrew)
{
    ErrorHandlerFake_Install(nullptr);

    for (int i = 0; i < 3; i++)
    {
        SolidSyslogZephyrLogger_Destroy();
        (void) ZephyrInitFake_RunAPPLICATION();
    }

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogZephyrLogger, DestroyWaitsForTheServiceThreadToEnd)
{
    SolidSyslogZephyrLogger_Destroy();

    CALLED_FAKE(ZephyrKernelFake_Join, ONCE);
    POINTERS_EQUAL(SolidSyslogZephyrLoggerThread, ZephyrKernelFake_LastJoined());
    CHECK_TRUE(ZephyrKernelFake_LastJoinWaitedForever());

    (void) ZephyrInitFake_RunAPPLICATION();
}

TEST(SolidSyslogZephyrLogger, DestroyWakesTheServiceThreadWhichEndsBeforeTheLoggerGoes)
{
    ZephyrSemFake_Reset();
    ZephyrKernelFake_SetJoinHook(RunTheServiceThreadToItsEnd);

    SolidSyslogZephyrLogger_Destroy();

    LONGS_EQUAL(1, givesBeforeTheJoin);
    CALLED_FAKE(ZephyrSemFake_Take, NEVER);

    (void) ZephyrInitFake_RunAPPLICATION();
}

TEST(SolidSyslogZephyrLogger, ThereIsNoLoggerAfterDestroy)
{
    SolidSyslogZephyrLogger_Destroy();

    POINTERS_EQUAL(nullptr, SolidSyslogZephyrLogger_Get());
    POINTERS_EQUAL(nullptr, SolidSyslogZephyrLogger_GetChannel());

    (void) ZephyrInitFake_RunAPPLICATION();
}

// This build has the logger install no handler, so the one the application
// installed before the logger was created is still in place after.
TEST(SolidSyslogZephyrLogger, WithNoHandlerChosenTheLoggerLeavesTheOneInPlace)
{
    SolidSyslogZephyrLogger_Destroy();
    ErrorHandlerFake_Install(nullptr);

    (void) ZephyrInitFake_RunAPPLICATION();
    SolidSyslog_Error(SOLIDSYSLOG_SEVERITY_ERROR, nullptr, SOLIDSYSLOG_CAT_BAD_CONFIG, 0);

    LONGS_EQUAL(1, ErrorHandlerFake_HandleCallCount());
}

TEST(SolidSyslogZephyrLogger, NamesEveryDetailItReports)
{
    STRCMP_EQUAL(
        "STRUCTURED_DATA_MISSING",
        SolidSyslogZephyrLoggerErrors_Name(SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_STRUCTURED_DATA_MISSING)
    );
    for (int32_t detail = 0; detail < SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_MAX; detail++)
    {
        CHECK_TRUE(SolidSyslogZephyrLoggerErrors_Name(detail) != nullptr);
    }
    POINTERS_EQUAL(nullptr, SolidSyslogZephyrLoggerErrors_Name(SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_MAX));
}

// Kconfig says how many elements the application adds, and the logger asks
// for each as it is created.
TEST(SolidSyslogZephyrLogger, TheRecordCarriesTheApplicationsStructuredDataAfterTheLoggersOwnInIndexOrder)
{
    std::string sdata = SentField(SYSLOG_FIELD_SDATA);

    std::string expectedEnd = "enterpriseId=\"32473\"][first@32473 detail=\"one\"][second@32473 detail=\"two\"]";
    CHECK_TRUE(sdata.size() >= expectedEnd.size());
    STRCMP_EQUAL(expectedEnd.c_str(), sdata.substr(sdata.size() - expectedEnd.size()).c_str());
}

TEST(SolidSyslogZephyrLogger, AnElementTheApplicationAnswersNullForIsReported)
{
    CreateTheLoggerAgainWithoutTheApplicationsFirstElement();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrLoggerErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_STRUCTURED_DATA_MISSING
    );
}

TEST(SolidSyslogZephyrLogger, ARecordGoesWithoutAnElementTheApplicationAnswersNullFor)
{
    CreateTheLoggerAgainWithoutTheApplicationsFirstElement();

    std::string sdata = SentField(SYSLOG_FIELD_SDATA);

    CHECK_TRUE(sdata.find("[first@32473") == std::string::npos);
    CHECK_TRUE(sdata.find("[second@32473 detail=\"two\"]") != std::string::npos);
}
