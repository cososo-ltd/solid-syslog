#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cstring>
#include <string>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SenderFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogPassthroughBuffer.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrChannel.h"
#include "SolidSyslogErrors.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogZephyrChannelErrors.h"
#include "SyslogFieldParser.h"
#include "ZephyrUserModeFake.h"

extern "C"
{
#include "SolidSyslogZephyrChannelPrivate.h"
}

// cppcheck-suppress constParameterCallback -- the signature is SolidSyslogHeaderFieldFunction's.
static void WriteContextAsField(struct SolidSyslogHeaderField* field, void* context)
{
    const char* value = static_cast<const char*>(context);
    SolidSyslogHeaderField_PrintUsAscii(field, value, strlen(value));
}

static char callersApp[] = "CallersApp";
static char callersId[] = "CallersId";

// clang-format off
TEST_GROUP(SolidSyslogZephyrChannel)
{
    struct SolidSyslogSender* sender = nullptr;
    struct SolidSyslogBuffer* buffer = nullptr;
    struct SolidSyslog* logger = nullptr;
    struct SolidSyslogZephyrChannelConfig config = {};
    struct SolidSyslogChannel* channel = nullptr;
    struct SolidSyslogChannel* pooled[SOLIDSYSLOG_CHANNEL_POOL_SIZE] = {};
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID47", "hello"};

    void setup() override
    {
        ZephyrUserModeFake_Reset();
        sender = SenderFake_Create();
        buffer = SolidSyslogPassthroughBuffer_Create(sender);
        struct SolidSyslogConfig loggerConfig = {};
        loggerConfig.Buffer = buffer;
        loggerConfig.Sender = sender;
        loggerConfig.Store = SolidSyslogNullStore_Get();
        logger = SolidSyslog_Create(&loggerConfig);
        config.Logger = logger;
    }

    void teardown() override
    {
        if (channel != nullptr)
        {
            SolidSyslogZephyrChannel_Destroy(channel);
        }
        for (auto* each : pooled)
        {
            if (each != nullptr)
            {
                SolidSyslogZephyrChannel_Destroy(each);
            }
        }
        SolidSyslog_Destroy(logger);
        SolidSyslogPassthroughBuffer_Destroy(buffer);
        SenderFake_Destroy(sender);
    }

    void create()
    {
        channel = SolidSyslogZephyrChannel_Create(&config);
    }

    [[nodiscard]] std::string field(int index) const
    {
        return SyslogField(SenderFake_LastBufferAsString(sender), index);
    }
};

// clang-format on

TEST(SolidSyslogZephyrChannel, AMessageLoggedThroughTheChannelReachesItsLogger)
{
    create();

    SolidSyslogChannel_Log(channel, &message);

    CALLED_FAKE_ON(SenderFake_Send, sender, ONCE);
    STRCMP_EQUAL("ID47", field(SYSLOG_FIELD_MSGID).c_str());
}

TEST(SolidSyslogZephyrChannel, TheRecordCarriesTheIdentityTheChannelWasCreatedWith)
{
    config.GetAppName = WriteContextAsField;
    config.GetAppNameContext = callersApp;
    config.GetProcessId = WriteContextAsField;
    config.GetProcessIdContext = callersId;
    create();

    SolidSyslogChannel_Log(channel, &message);

    STRCMP_EQUAL("CallersApp", field(SYSLOG_FIELD_APP_NAME).c_str());
    STRCMP_EQUAL("CallersId", field(SYSLOG_FIELD_PROCID).c_str());
}

TEST(SolidSyslogZephyrChannel, CreateWithNoConfigIsReportedAndGivesAChannelThatCarriesNothing)
{
    ErrorHandlerFake_Install(nullptr);

    channel = SolidSyslogZephyrChannel_Create(nullptr);
    SolidSyslogChannel_Log(channel, &message);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrChannelErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_CONFIG
    );
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
    channel = nullptr;
}

TEST(SolidSyslogZephyrChannel, CreateWithNoLoggerIsReportedAndGivesAChannelThatCarriesNothing)
{
    config.Logger = nullptr;
    ErrorHandlerFake_Install(nullptr);

    channel = SolidSyslogZephyrChannel_Create(&config);
    SolidSyslogChannel_Log(channel, &message);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrChannelErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_LOGGER
    );
    channel = nullptr;
}

TEST(SolidSyslogZephyrChannel, CreateFromAnExhaustedPoolIsReportedAndGivesAChannelThatCarriesNothing)
{
    for (auto& each : pooled)
    {
        each = SolidSyslogZephyrChannel_Create(&config);
    }
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogChannel* overflow = SolidSyslogZephyrChannel_Create(&config);
    SolidSyslogChannel_Log(overflow, &message);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrChannelErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_CHANNEL_ERROR_POOL_EXHAUSTED
    );
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogZephyrChannel, WhatIsLoggedThroughADestroyedChannelWhoseSlotIsFreeIsDropped)
{
    create();
    SolidSyslogZephyrChannel_Destroy(channel);

    SolidSyslogChannel_Log(channel, &message);
    create();

    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogZephyrChannel, ARequestForASlotBeyondThePoolReachesNoLogger)
{
    struct SolidSyslogRequest request = {};
    create();
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrChannel_LogRequest(SOLIDSYSLOG_CHANNEL_POOL_SIZE, &request);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogLoggerErrorSource,
        SOLIDSYSLOG_CAT_BAD_ARGUMENT,
        SOLIDSYSLOG_ERROR_LOG_NULL_HANDLE
    );
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogZephyrChannel, ARequestForADestroyedChannelsSlotReachesNoLogger)
{
    struct SolidSyslogRequest request = {};
    create();
    SolidSyslogZephyrChannel_Destroy(channel);
    channel = nullptr;

    SolidSyslogZephyrChannel_LogRequest(0, &request);

    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogZephyrChannel, DestroyOfAHandleThePoolDoesNotHoldIsReported)
{
    struct SolidSyslogChannel stranger = {};
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrChannel_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrChannelErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrChannel, DestroyingAChannelTwiceReportsTheSecond)
{
    channel = SolidSyslogZephyrChannel_Create(&config);
    SolidSyslogZephyrChannel_Destroy(channel);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrChannel_Destroy(channel);

    channel = nullptr;
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrChannelErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrChannel, TheErrorSourceNamesItsDetailsThroughChannelErrors)
{
    STRCMP_EQUAL("ZephyrChannel", SolidSyslogZephyrChannelErrorSource.Name);
    POINTERS_EQUAL(SolidSyslogChannelErrors_Name, SolidSyslogZephyrChannelErrorSource.DetailName);
}

TEST(SolidSyslogZephyrChannel, FromUserModeTheRequestIsCopiedToTheSystemSideAndTheRecordArrives)
{
    create();
    ZephyrUserModeFake_EnterUserMode();

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(1, ZephyrUserModeFake_CopyCallCount());
    LONGS_EQUAL(sizeof(struct SolidSyslogRequest), ZephyrUserModeFake_LastCopySize());
    CALLED_FAKE_ON(SenderFake_Send, sender, ONCE);
}

TEST(SolidSyslogZephyrChannel, ARequestTheCallerCannotReadIsAnOopsAndNothingIsLogged)
{
    create();
    ZephyrUserModeFake_EnterUserMode();
    ZephyrUserModeFake_FailNextCopy();

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(1, ZephyrUserModeFake_OopsCallCount());
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogZephyrChannel, EachTextTheRequestCarriesIsCheckedForTheCallerBeforeItIsRead)
{
    config.GetAppName = WriteContextAsField;
    config.GetAppNameContext = callersApp;
    create();
    ZephyrUserModeFake_EnterUserMode();

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(3, ZephyrUserModeFake_ReadCheckCallCount());
    CHECK_TRUE(ZephyrUserModeFake_ReadWasChecked(message.MessageId, strlen(message.MessageId)));
    CHECK_TRUE(ZephyrUserModeFake_ReadWasChecked(message.Msg, strlen(message.Msg)));
}

TEST(SolidSyslogZephyrChannel, ATextTheCallerCannotReadIsAnOopsAndNothingIsLogged)
{
    create();
    ZephyrUserModeFake_EnterUserMode();
    ZephyrUserModeFake_DenyReadAt(message.Msg);

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(1, ZephyrUserModeFake_OopsCallCount());
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogZephyrChannel, ARequestChangedAfterTheCallBeganIsLoggedAsItWasSent)
{
    create();
    ZephyrUserModeFake_EnterUserMode();
    ZephyrUserModeFake_OverwriteSourceAfterCopy();

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(0, ZephyrUserModeFake_OopsCallCount());
    STRCMP_EQUAL("ID47", field(SYSLOG_FIELD_MSGID).c_str());
}

TEST(SolidSyslogZephyrChannel, ATextWithNoBytesIsAbsentWhateverLengthItClaims)
{
    create();
    ZephyrUserModeFake_EnterUserMode();
    struct SolidSyslogRequest request = {};
    request.Msg.Length = 5;

    channel->Submit(channel, &request);

    LONGS_EQUAL(0, ZephyrUserModeFake_ReadCheckCallCount());
    CALLED_FAKE_ON(SenderFake_Send, sender, ONCE);
}
