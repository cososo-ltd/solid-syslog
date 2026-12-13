#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <vector>

#include "ErrorHandlerFake.h"
#include "SenderFake.h"
#include "SocketFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogChannelCategories.h"
#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogPassthroughBuffer.h"
#include "SolidSyslogPosixChannel.h"
#include "SolidSyslogPosixChannelReceiver.h"
#include "SolidSyslogPosixChannelReceiverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SyslogFieldParser.h"

// cppcheck-suppress constParameterCallback -- the signature is SolidSyslogHeaderFieldFunction's.
static void WriteContextAsField(struct SolidSyslogHeaderField* field, void* context)
{
    const char* value = static_cast<const char*>(context);
    SolidSyslogHeaderField_PrintUsAscii(field, value, strlen(value));
}

static char callersApp[] = "CallersApp";
static char callersId[] = "CallersId";

// clang-format off
TEST_GROUP(SolidSyslogPosixChannelReceiver)
{
    struct SolidSyslogSender* sender = nullptr;
    struct SolidSyslogBuffer* buffer = nullptr;
    struct SolidSyslog* logger = nullptr;
    struct SolidSyslogPosixChannelReceiverConfig config = {};
    struct SolidSyslogPosixChannelReceiver* receiver = nullptr;
    struct SolidSyslogPosixChannelReceiver* pooled[SOLIDSYSLOG_CHANNEL_POOL_SIZE] = {};
    struct SolidSyslogChannel* channel = nullptr;
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID47", "hello"};

    void setup() override
    {
        SocketFake_Reset();
        sender = SenderFake_Create();
        buffer = SolidSyslogPassthroughBuffer_Create(sender);
        struct SolidSyslogConfig loggerConfig = {};
        loggerConfig.Buffer = buffer;
        loggerConfig.Sender = sender;
        loggerConfig.Store = SolidSyslogNullStore_Get();
        logger = SolidSyslog_Create(&loggerConfig);
        config.Logger = logger;
        config.SocketPath = "/run/logger.sock";
        config.Mode = 0660;
    }

    void teardown() override
    {
        if (channel != nullptr)
        {
            SolidSyslogPosixChannel_Destroy(channel);
        }
        if (receiver != nullptr)
        {
            SolidSyslogPosixChannelReceiver_Destroy(receiver);
        }
        for (auto* each : pooled)
        {
            if (each != nullptr)
            {
                SolidSyslogPosixChannelReceiver_Destroy(each);
            }
        }
        SolidSyslog_Destroy(logger);
        SolidSyslogPassthroughBuffer_Destroy(buffer);
        SenderFake_Destroy(sender);
    }

    void create()
    {
        receiver = SolidSyslogPosixChannelReceiver_Create(&config);
    }

    /* What a caller's channel sends, handed to the receiver's socket. */
    void aCallerLogs()
    {
        struct SolidSyslogPosixChannelConfig callerConfig = {};
        callerConfig.SocketPath = config.SocketPath;
        callerConfig.GetAppName = WriteContextAsField;
        callerConfig.GetAppNameContext = callersApp;
        callerConfig.GetProcessId = WriteContextAsField;
        callerConfig.GetProcessIdContext = callersId;
        channel = SolidSyslogPosixChannel_Create(&callerConfig);
        SolidSyslogChannel_Log(channel, &message);
        SocketFake_SetRecvData(SocketFake_LastBuf(), SocketFake_LastLen());
    }

    [[nodiscard]] std::string field(int index) const
    {
        return SyslogField(SenderFake_LastBufferAsString(sender), index);
    }
};

// clang-format on

TEST(SolidSyslogPosixChannelReceiver, ARequestACallerSentBecomesARecordWithTheCallersIdentityAndMessage)
{
    create();
    aCallerLogs();

    CHECK_TRUE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CALLED_FAKE_ON(SenderFake_Send, sender, ONCE);
    STRCMP_EQUAL("<134>1", field(SYSLOG_FIELD_HEADER).c_str());
    STRCMP_EQUAL("CallersApp", field(SYSLOG_FIELD_APP_NAME).c_str());
    STRCMP_EQUAL("CallersId", field(SYSLOG_FIELD_PROCID).c_str());
    STRCMP_EQUAL("ID47", field(SYSLOG_FIELD_MSGID).c_str());
    STRCMP_EQUAL("hello", SyslogMsg(SenderFake_LastBufferAsString(sender)).c_str());
}

TEST(SolidSyslogPosixChannelReceiver, WithNothingWaitingServiceSaysSoAndMakesNoRecord)
{
    create();

    CHECK_FALSE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogPosixChannelReceiver, ServiceReadsFromItsOwnSocketWithoutWaiting)
{
    create();
    int fd = SocketFake_SocketFd();

    (void) SolidSyslogPosixChannelReceiver_Service(receiver);

    LONGS_EQUAL(fd, SocketFake_LastRecvFd());
    LONGS_EQUAL(MSG_DONTWAIT, SocketFake_LastRecvFlags());
}

TEST(SolidSyslogPosixChannelReceiver, TheSocketIsADatagramSocketBoundToThePath)
{
    create();

    LONGS_EQUAL(AF_UNIX, SocketFake_SocketDomain());
    LONGS_EQUAL(SOCK_DGRAM, SocketFake_SocketType());
    LONGS_EQUAL(SocketFake_SocketFd(), SocketFake_LastBindFd());
    STRCMP_EQUAL("/run/logger.sock", SocketFake_LastBindPath());
}

TEST(SolidSyslogPosixChannelReceiver, TheModeIsSetBeforeTheSocketHasANameAndAgainOnItsFile)
{
    create();

    STRCMP_EQUAL("socket fchmod unlink bind chmod", SocketFake_CallLog());
    LONGS_EQUAL(SocketFake_SocketFd(), SocketFake_LastFchmodFd());
    LONGS_EQUAL(0660, SocketFake_LastFchmodMode());
    STRCMP_EQUAL("/run/logger.sock", SocketFake_LastChmodPath());
    LONGS_EQUAL(0660, SocketFake_LastChmodMode());
}

TEST(SolidSyslogPosixChannelReceiver, ASocketFileLeftAtThePathIsRemovedBeforeTheBind)
{
    create();

    STRCMP_EQUAL("/run/logger.sock", SocketFake_LastUnlinkPath());
}
