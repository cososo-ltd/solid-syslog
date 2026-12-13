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

    void destroy()
    {
        SolidSyslogPosixChannelReceiver_Destroy(receiver);
        receiver = nullptr;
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

#define CHECK_CREATE_REFUSED(category, detail)                         \
    {                                                                  \
        CHECK_ERROR_REPORTED_ONCE(                                     \
            SOLIDSYSLOG_SEVERITY_CRITICAL,                             \
            &SolidSyslogPosixChannelReceiverErrorSource,               \
            category,                                                  \
            detail                                                     \
        );                                                             \
        CHECK_FALSE(SolidSyslogPosixChannelReceiver_Service(refused)); \
        CALLED_FAKE(SocketFake_Recv, NEVER);                           \
    }

#define CHECK_SOCKET_CLOSED_AND_FILE_LEFT() STRCMP_EQUAL("socket fchmod unlink bind chmod close", SocketFake_CallLog())

#define CHECK_CREATE_FAILED(detail, nativeCode)                        \
    {                                                                  \
        CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(                    \
            SOLIDSYSLOG_SEVERITY_CRITICAL,                             \
            &SolidSyslogPosixChannelReceiverErrorSource,               \
            SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED,                    \
            detail,                                                    \
            nativeCode                                                 \
        );                                                             \
        CHECK_FALSE(SolidSyslogPosixChannelReceiver_Service(refused)); \
        CALLED_FAKE(SocketFake_Recv, NEVER);                           \
    }

TEST(SolidSyslogPosixChannelReceiver, CreateWithNoConfigIsReportedAndGivesAReceiverThatReceivesNothing)
{
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(nullptr);

    CHECK_CREATE_REFUSED(SOLIDSYSLOG_CAT_BAD_CONFIG, SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_CONFIG);
}

TEST(SolidSyslogPosixChannelReceiver, CreateWithNoLoggerIsReportedAndGivesAReceiverThatReceivesNothing)
{
    config.Logger = nullptr;
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_REFUSED(SOLIDSYSLOG_CAT_BAD_CONFIG, SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_LOGGER);
}

TEST(SolidSyslogPosixChannelReceiver, CreateWithNoSocketPathIsReportedAndGivesAReceiverThatReceivesNothing)
{
    config.SocketPath = nullptr;
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_REFUSED(SOLIDSYSLOG_CAT_BAD_CONFIG, SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_SOCKET_PATH);
}

TEST(SolidSyslogPosixChannelReceiver, ASocketPathThatFillsTheAddressWithNoRoomForItsTerminatorIsRefused)
{
    std::string tooLong(sizeof(sockaddr_un::sun_path), 'p');
    config.SocketPath = tooLong.c_str();
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_REFUSED(SOLIDSYSLOG_CAT_BAD_CONFIG, SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_TOO_LONG);
}

TEST(SolidSyslogPosixChannelReceiver, APathThatHoldsSomethingOtherThanASocketIsRefusedAndLeftAsItIs)
{
    SocketFake_SetPathHolds(SOCKETFAKE_PATH_HOLDS_A_FILE);
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_REFUSED(SOLIDSYSLOG_CAT_BAD_CONFIG, SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_NOT_A_SOCKET);
    STRCMP_EQUAL("", SocketFake_CallLog());
}

TEST(SolidSyslogPosixChannelReceiver, APathThatCannotBeToldFromAnAbsentOneIsRefusedAndLeftAsItIs)
{
    SocketFake_FailNextLstatWithErrno(EOVERFLOW);
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_REFUSED(SOLIDSYSLOG_CAT_BAD_CONFIG, SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_NOT_A_SOCKET);
    STRCMP_EQUAL("", SocketFake_CallLog());
}

TEST(SolidSyslogPosixChannelReceiver, ASocketLeftAtThePathIsNoReasonToRefuseIt)
{
    SocketFake_SetPathHolds(SOCKETFAKE_PATH_HOLDS_A_SOCKET);
    ErrorHandlerFake_Install(nullptr);

    create();

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
    LONGS_EQUAL(1, SocketFake_UnlinkCallCount());
}

TEST(SolidSyslogPosixChannelReceiver, TheLongestSocketPathAnAddressHoldsIsAccepted)
{
    std::string longest(sizeof(sockaddr_un::sun_path) - 1U, 'p');
    config.SocketPath = longest.c_str();

    create();

    STRCMP_EQUAL(longest.c_str(), SocketFake_LastBindPath());
}

TEST(SolidSyslogPosixChannelReceiver, CreateFromAnExhaustedPoolIsReportedAndGivesAReceiverThatReceivesNothing)
{
    for (auto& each : pooled)
    {
        each = SolidSyslogPosixChannelReceiver_Create(&config);
    }
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_REFUSED(SOLIDSYSLOG_CAT_POOL_EXHAUSTED, SOLIDSYSLOG_CHANNEL_ERROR_POOL_EXHAUSTED);
}

TEST(SolidSyslogPosixChannelReceiver, ASocketThatCannotBeOpenedIsReportedWithItsErrno)
{
    SocketFake_SetSocketFails(true);
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_FAILED(SOLIDSYSLOG_CHANNEL_ERROR_SOCKET_FAILED, ENFILE);
    STRCMP_EQUAL("socket", SocketFake_CallLog());
}

TEST(SolidSyslogPosixChannelReceiver, AModeTheSocketWillNotTakeIsReportedAndTheSocketIsClosedUnbound)
{
    SocketFake_FailNextFchmodWithErrno(EPERM);
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_FAILED(SOLIDSYSLOG_CHANNEL_ERROR_SET_MODE_FAILED, EPERM);
    STRCMP_EQUAL("socket fchmod close", SocketFake_CallLog());
}

TEST(SolidSyslogPosixChannelReceiver, AFileAtThePathThatCannotBeRemovedIsReportedAndTheSocketIsClosedUnbound)
{
    SocketFake_FailNextUnlinkWithErrno(EACCES);
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_FAILED(SOLIDSYSLOG_CHANNEL_ERROR_REMOVE_FAILED, EACCES);
    STRCMP_EQUAL("socket fchmod unlink close", SocketFake_CallLog());
}

TEST(SolidSyslogPosixChannelReceiver, NoFileAtThePathIsNotAFault)
{
    SocketFake_FailNextUnlinkWithErrno(ENOENT);
    ErrorHandlerFake_Install(nullptr);

    create();

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
    CALLED_FAKE(SocketFake_Bind, ONCE);
}

TEST(SolidSyslogPosixChannelReceiver, ABindThatFailsIsReportedAndTheSocketIsClosed)
{
    SocketFake_FailNextBindWithErrno(EADDRINUSE);
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_FAILED(SOLIDSYSLOG_CHANNEL_ERROR_BIND_FAILED, EADDRINUSE);
    STRCMP_EQUAL("socket fchmod unlink bind close", SocketFake_CallLog());
}

TEST(SolidSyslogPosixChannelReceiver, AModeTheFileWillNotTakeIsReportedAndTheSocketIsClosedAndItsFileRemoved)
{
    SocketFake_FailNextChmodWithErrno(EPERM);
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogPosixChannelReceiver* refused = SolidSyslogPosixChannelReceiver_Create(&config);

    CHECK_CREATE_FAILED(SOLIDSYSLOG_CHANNEL_ERROR_SET_MODE_FAILED, EPERM);
    STRCMP_EQUAL("socket fchmod unlink bind chmod close unlink", SocketFake_CallLog());
}

TEST(SolidSyslogPosixChannelReceiver, ASocketThatCannotBeBoundLeavesItsSlotFree)
{
    for (size_t i = 0; i < SOLIDSYSLOG_CHANNEL_POOL_SIZE; i++)
    {
        SocketFake_FailNextBindWithErrno(EADDRINUSE);
        (void) SolidSyslogPosixChannelReceiver_Create(&config);
    }
    ErrorHandlerFake_Install(nullptr);

    create();

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogPosixChannelReceiver, DestroyClosesTheSocketAndRemovesItsFile)
{
    create();
    int fd = SocketFake_SocketFd();

    SolidSyslogPosixChannelReceiver_Destroy(receiver);
    receiver = nullptr;

    STRCMP_EQUAL("socket fchmod unlink bind chmod close unlink", SocketFake_CallLog());
    LONGS_EQUAL(fd, SocketFake_LastClosedFd());
    STRCMP_EQUAL("/run/logger.sock", SocketFake_LastUnlinkPath());
}

TEST(SolidSyslogPosixChannelReceiver, DestroyLeavesAFileAnotherReceiverHasPutAtThePath)
{
    create();
    SocketFake_SetFileIdentity(1UL, 2UL);

    destroy();

    CHECK_SOCKET_CLOSED_AND_FILE_LEFT();
}

TEST(SolidSyslogPosixChannelReceiver, DestroyLeavesAFileOfTheSameNumberOnAnotherDevice)
{
    create();
    SocketFake_SetFileIdentity(2UL, 1UL);

    destroy();

    CHECK_SOCKET_CLOSED_AND_FILE_LEFT();
}

TEST(SolidSyslogPosixChannelReceiver, DestroyRemovesNothingWhereItsFileHasGone)
{
    create();
    SocketFake_SetPathHolds(SOCKETFAKE_PATH_HOLDS_NOTHING);

    destroy();

    CHECK_SOCKET_CLOSED_AND_FILE_LEFT();
}

TEST(SolidSyslogPosixChannelReceiver, AReceiverThatCouldNotTellWhichFileIsItsOwnRemovesNone)
{
    SocketFake_BindMakesNoFile();
    create();
    SocketFake_SetPathHolds(SOCKETFAKE_PATH_HOLDS_A_SOCKET);

    destroy();

    CHECK_SOCKET_CLOSED_AND_FILE_LEFT();
}

TEST(SolidSyslogPosixChannelReceiver, ADestroyedReceiverReceivesNothing)
{
    create();
    SolidSyslogPosixChannelReceiver_Destroy(receiver);

    CHECK_FALSE(SolidSyslogPosixChannelReceiver_Service(receiver));
    receiver = nullptr;

    CALLED_FAKE(SocketFake_Recv, NEVER);
}

TEST(SolidSyslogPosixChannelReceiver, ServiceOfNoReceiverReceivesNothing)
{
    CHECK_FALSE(SolidSyslogPosixChannelReceiver_Service(nullptr));
}

TEST(SolidSyslogPosixChannelReceiver, DestroyOfAHandleThePoolDoesNotHoldIsReported)
{
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogPosixChannelReceiver_Destroy(nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixChannelReceiverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogPosixChannelReceiver, DestroyingAReceiverTwiceReportsTheSecond)
{
    create();
    SolidSyslogPosixChannelReceiver_Destroy(receiver);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogPosixChannelReceiver_Destroy(receiver);

    receiver = nullptr;
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixChannelReceiverErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogPosixChannelReceiver, TheErrorSourceNamesItsDetailsThroughChannelErrors)
{
    STRCMP_EQUAL("PosixChannelReceiver", SolidSyslogPosixChannelReceiverErrorSource.Name);
    POINTERS_EQUAL(SolidSyslogChannelErrors_Name, SolidSyslogPosixChannelReceiverErrorSource.DetailName);
}

static const uint8_t headerOnly[] = {1, 16, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

#define CHECK_REQUEST_REFUSED_ONCE(detail)           \
    CHECK_ERROR_REPORTED_ONCE(                       \
        SOLIDSYSLOG_SEVERITY_WARNING,                \
        &SolidSyslogPosixChannelReceiverErrorSource, \
        SOLIDSYSLOG_CAT_CHANNEL_REQUEST_REFUSED,     \
        detail                                       \
    )

TEST(SolidSyslogPosixChannelReceiver, ARequestWithNoTextsIsARecordOfNilValues)
{
    create();
    SocketFake_SetRecvData(headerOnly, sizeof(headerOnly));

    CHECK_TRUE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CALLED_FAKE_ON(SenderFake_Send, sender, ONCE);
    STRCMP_EQUAL("-", field(SYSLOG_FIELD_APP_NAME).c_str());
}

TEST(SolidSyslogPosixChannelReceiver, ADatagramShorterThanItsHeaderIsTakenRefusedAndReported)
{
    create();
    SocketFake_SetRecvData(headerOnly, sizeof(headerOnly) - 1U);
    ErrorHandlerFake_Install(nullptr);

    CHECK_TRUE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CHECK_REQUEST_REFUSED_ONCE(SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TOO_SHORT);
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogPosixChannelReceiver, AnEmptyDatagramIsTakenRefusedAndReported)
{
    create();
    SocketFake_SetRecvData("", 0U);
    ErrorHandlerFake_Install(nullptr);

    CHECK_TRUE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CHECK_REQUEST_REFUSED_ONCE(SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TOO_SHORT);
}

TEST(SolidSyslogPosixChannelReceiver, ADatagramOfAnotherVersionIsRefusedAndReported)
{
    std::vector<uint8_t> datagram(headerOnly, headerOnly + sizeof(headerOnly));
    datagram[0] = 2;
    create();
    SocketFake_SetRecvData(datagram.data(), datagram.size());
    ErrorHandlerFake_Install(nullptr);

    CHECK_TRUE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CHECK_REQUEST_REFUSED_ONCE(SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_VERSION_UNKNOWN);
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogPosixChannelReceiver, ATextThatRunsPastTheEndOfItsDatagramIsRefusedAndReported)
{
    std::vector<uint8_t> datagram(headerOnly, headerOnly + sizeof(headerOnly));
    datagram[21] = 5; // MSG claims five bytes
    datagram.insert(datagram.end(), {'h', 'e', 'l', 'l'});
    create();
    SocketFake_SetRecvData(datagram.data(), datagram.size());
    ErrorHandlerFake_Install(nullptr);

    CHECK_TRUE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CHECK_REQUEST_REFUSED_ONCE(SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TEXT_PAST_END);
    CALLED_FAKE_ON(SenderFake_Send, sender, NEVER);
}

TEST(SolidSyslogPosixChannelReceiver, AnEarlierTextThatRunsPastTheEndIsRefusedWhateverFollowsIt)
{
    std::vector<uint8_t> datagram(headerOnly, headerOnly + sizeof(headerOnly));
    datagram[14] = 0xFF; // MSGID claims 65280 bytes
    datagram.insert(datagram.end(), {'h', 'e', 'l', 'l'});
    create();
    SocketFake_SetRecvData(datagram.data(), datagram.size());
    ErrorHandlerFake_Install(nullptr);

    CHECK_TRUE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CHECK_REQUEST_REFUSED_ONCE(SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TEXT_PAST_END);
}

TEST(SolidSyslogPosixChannelReceiver, ARunOfRefusedRequestsIsReportedOnce)
{
    create();
    ErrorHandlerFake_Install(nullptr);

    SocketFake_SetRecvData(headerOnly, 3);
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);
    SocketFake_SetRecvData(headerOnly, 3);
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogPosixChannelReceiver, ARequestThatMakesARecordEndsTheRunOfRefusals)
{
    create();
    SocketFake_SetRecvData(headerOnly, 3);
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);
    SocketFake_SetRecvData(headerOnly, sizeof(headerOnly));
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);
    ErrorHandlerFake_Install(nullptr);

    SocketFake_SetRecvData(headerOnly, 3);
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);

    CHECK_REQUEST_REFUSED_ONCE(SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TOO_SHORT);
}

TEST(SolidSyslogPosixChannelReceiver, AReceiveThatFailsIsReportedWithItsErrnoAndNothingIsTaken)
{
    create();
    SocketFake_FailNextRecvWithErrno(EBADF);
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogPosixChannelReceiverErrorSource,
        SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED,
        SOLIDSYSLOG_CHANNEL_ERROR_RECEIVE_FAILED,
        EBADF
    );
}

TEST(SolidSyslogPosixChannelReceiver, AnInterruptedReceiveIsNothingWaitingAndNotAFault)
{
    create();
    SocketFake_FailNextRecvWithErrno(EINTR);
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogPosixChannelReceiver, ARunOfFailedReceivesIsReportedOnce)
{
    create();
    ErrorHandlerFake_Install(nullptr);

    SocketFake_FailNextRecvWithErrno(EBADF);
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);
    SocketFake_FailNextRecvWithErrno(EBADF);
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogPosixChannelReceiver, ADatagramTakenEndsTheRunOfFailedReceives)
{
    create();
    SocketFake_FailNextRecvWithErrno(EBADF);
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);
    SocketFake_SetRecvData(headerOnly, sizeof(headerOnly));
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);
    ErrorHandlerFake_Install(nullptr);

    SocketFake_FailNextRecvWithErrno(EBADF);
    (void) SolidSyslogPosixChannelReceiver_Service(receiver);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogPosixChannelReceiver, ARequestThatSaysOthersWereLostBeforeItIsReportedWithTheirCount)
{
    std::vector<uint8_t> datagram(headerOnly, headerOnly + sizeof(headerOnly));
    datagram[9] = 3;
    create();
    SocketFake_SetRecvData(datagram.data(), datagram.size());
    ErrorHandlerFake_Install(nullptr);

    CHECK_TRUE(SolidSyslogPosixChannelReceiver_Service(receiver));

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixChannelReceiverErrorSource,
        SOLIDSYSLOG_CAT_CHANNEL_REQUESTS_LOST,
        SOLIDSYSLOG_CHANNEL_ERROR_REQUESTS_NOT_SENT,
        3
    );
    CALLED_FAKE_ON(SenderFake_Send, sender, ONCE);
}

TEST(SolidSyslogPosixChannelReceiver, ARequestWithNoneLostBeforeItReportsNothing)
{
    create();
    SocketFake_SetRecvData(headerOnly, sizeof(headerOnly));
    ErrorHandlerFake_Install(nullptr);

    (void) SolidSyslogPosixChannelReceiver_Service(receiver);

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogPosixChannelReceiver, ACountTooLargeForTheReportIsReportedAsTheLargestItHolds)
{
    std::vector<uint8_t> datagram(headerOnly, headerOnly + sizeof(headerOnly));
    datagram[9] = 0xFF;
    datagram[10] = 0xFF;
    datagram[11] = 0xFF;
    datagram[12] = 0xFF;
    create();
    SocketFake_SetRecvData(datagram.data(), datagram.size());
    ErrorHandlerFake_Install(nullptr);

    (void) SolidSyslogPosixChannelReceiver_Service(receiver);

    LONGS_EQUAL(INT32_MAX, ErrorHandlerFake_LastNativeCode());
}
