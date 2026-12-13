#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cstdint>
#include <cerrno>
#include <cstring>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>

#include "ErrorHandlerFake.h"
#include "SocketFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogChannelCategories.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogPosixChannel.h"
#include "SolidSyslogPosixChannelErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogTunables.h"

// cppcheck-suppress constParameterCallback -- the signature is SolidSyslogHeaderFieldFunction's.
static void WriteContextAsField(struct SolidSyslogHeaderField* field, void* context)
{
    const char* value = static_cast<const char*>(context);
    SolidSyslogHeaderField_PrintUsAscii(field, value, strlen(value));
}

static char callersApp[] = "App";
static char callersId[] = "77";

enum
{
    WIRE_HEADER_BYTES = 23
};

// clang-format off
TEST_GROUP(SolidSyslogPosixChannel)
{
    struct SolidSyslogPosixChannelConfig config = {};
    struct SolidSyslogChannel* channel = nullptr;
    struct SolidSyslogChannel* pooled[SOLIDSYSLOG_CHANNEL_POOL_SIZE] = {};
    struct SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, "ID47", "hello"};

    void setup() override
    {
        SocketFake_Reset();
        config.SocketPath = "/run/logger.sock";
    }

    void teardown() override
    {
        if (channel != nullptr)
        {
            SolidSyslogPosixChannel_Destroy(channel);
        }
        for (auto* each : pooled)
        {
            if (each != nullptr)
            {
                SolidSyslogPosixChannel_Destroy(each);
            }
        }
    }

    void create()
    {
        channel = SolidSyslogPosixChannel_Create(&config);
    }

    [[nodiscard]] static const uint8_t* datagram()
    {
        return static_cast<const uint8_t*>(SocketFake_LastBuf());
    }

    void logWhileNothingCanBeSent(int times)
    {
        SocketFake_SetSendtoFails(true);
        for (int i = 0; i < times; i++)
        {
            SolidSyslogChannel_Log(channel, &message);
        }
        SocketFake_SetSendtoFails(false);
    }

    /* The count of lost requests the last datagram carried. */
    [[nodiscard]] static uint32_t lostCarried()
    {
        uint32_t lost = 0U;
        for (size_t i = 0U; i < sizeof(lost); i++)
        {
            lost |= static_cast<uint32_t>(datagram()[9U + i]) << (8U * i);
        }
        return lost;
    }
};

// clang-format on

TEST(SolidSyslogPosixChannel, AMessageLoggedThroughTheChannelIsSentAsOneDatagramToTheSocket)
{
    create();

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(AF_UNIX, SocketFake_SocketDomain());
    LONGS_EQUAL(SOCK_DGRAM, SocketFake_SocketType());
    CALLED_FAKE(SocketFake_Sendto, ONCE);
    LONGS_EQUAL(SocketFake_SocketFd(), SocketFake_LastSendtoFd());
    STRCMP_EQUAL("/run/logger.sock", SocketFake_LastSendtoPath());
}

TEST(SolidSyslogPosixChannel, ASendNeverWaitsAndRaisesNoSignal)
{
    create();

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(MSG_DONTWAIT | MSG_NOSIGNAL, SocketFake_LastFlags());
}

TEST(SolidSyslogPosixChannel, TheDatagramCarriesItsVersionThePrivalPartsAndEachTextWithItsLength)
{
    config.GetAppName = WriteContextAsField;
    config.GetAppNameContext = callersApp;
    config.GetProcessId = WriteContextAsField;
    config.GetProcessIdContext = callersId;
    create();

    SolidSyslogChannel_Log(channel, &message);

    static const uint8_t expected[] = {
        1, // version
        16,  0,   0,   0, // facility local0
        6,   0,   0,   0, // severity informational
        0,   0,   0,   0, // requests lost before this one
        4,   0, // MSGID length
        3,   0, // APP-NAME length
        2,   0, // PROCID length
        0,   0, // structured data length
        5,   0, // MSG length
        'I', 'D', '4', '7', 'A', 'p', 'p', '7', '7', 'h', 'e', 'l', 'l', 'o',
    };
    LONGS_EQUAL(sizeof(expected), SocketFake_LastLen());
    MEMCMP_EQUAL(expected, datagram(), sizeof(expected));
}

TEST(SolidSyslogPosixChannel, TextsBeyondWhatADatagramHoldsAreCutAndTheLengthsSayWhatWasSent)
{
    static char sd[SOLIDSYSLOG_MAX_MESSAGE_SIZE - 2U];
    static char msg[8] = {'m', 's', 'g', 'm', 's', 'g', 'm', 's'};
    memset(sd, 's', sizeof(sd));
    struct SolidSyslogRequest request = {};
    request.Sd = {sd, sizeof(sd)};
    request.Msg = {msg, sizeof(msg)};
    create();

    channel->Submit(channel, &request);

    LONGS_EQUAL(WIRE_HEADER_BYTES + SOLIDSYSLOG_MAX_MESSAGE_SIZE, SocketFake_LastLen());
    LONGS_EQUAL(sizeof(sd) & 0xFFU, datagram()[19]);
    LONGS_EQUAL(sizeof(sd) >> 8U, datagram()[20]);
    LONGS_EQUAL(2, datagram()[21]);
    LONGS_EQUAL(0, datagram()[22]);
}

TEST(SolidSyslogPosixChannel, ARequestThatCouldNotBeSentIsCountedInTheNextThatIs)
{
    create();
    logWhileNothingCanBeSent(1);

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(1, lostCarried());
}

TEST(SolidSyslogPosixChannel, ACountIsCarriedOnce)
{
    create();
    logWhileNothingCanBeSent(1);
    SolidSyslogChannel_Log(channel, &message);

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(0, lostCarried());
}

TEST(SolidSyslogPosixChannel, ACountWhoseOwnRequestCouldNotBeSentIsCarriedByTheNext)
{
    create();
    logWhileNothingCanBeSent(3);

    SolidSyslogChannel_Log(channel, &message);

    LONGS_EQUAL(3, lostCarried());
}

TEST(SolidSyslogPosixChannel, TheSocketPathIsCopiedSoItNeedNotOutliveCreate)
{
    char path[] = "/run/copied.sock";
    config.SocketPath = path;
    create();
    path[5] = 'X';

    SolidSyslogChannel_Log(channel, &message);

    STRCMP_EQUAL("/run/copied.sock", SocketFake_LastSendtoPath());
}

TEST(SolidSyslogPosixChannel, ASendThatFailsIsDroppedAndNotReported)
{
    create();
    ErrorHandlerFake_Install(nullptr);
    SocketFake_SetSendtoFails(true);

    SolidSyslogChannel_Log(channel, &message);

    CALLED_FAKE(SocketFake_Sendto, ONCE);
    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogPosixChannel, CreateWithNoConfigIsReportedAndGivesAChannelThatCarriesNothing)
{
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogChannel* refused = SolidSyslogPosixChannel_Create(nullptr);
    SolidSyslogChannel_Log(refused, &message);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogPosixChannelErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_CONFIG
    );
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogPosixChannel, CreateWithNoSocketPathIsReportedAndGivesAChannelThatCarriesNothing)
{
    config.SocketPath = nullptr;
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogChannel* refused = SolidSyslogPosixChannel_Create(&config);
    SolidSyslogChannel_Log(refused, &message);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogPosixChannelErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_SOCKET_PATH
    );
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogPosixChannel, ASocketPathThatFillsTheAddressWithNoRoomForItsTerminatorIsRefused)
{
    std::string tooLong(sizeof(sockaddr_un::sun_path), 'p');
    config.SocketPath = tooLong.c_str();
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogChannel* refused = SolidSyslogPosixChannel_Create(&config);
    SolidSyslogChannel_Log(refused, &message);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogPosixChannelErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_TOO_LONG
    );
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogPosixChannel, TheLongestSocketPathAnAddressHoldsIsAccepted)
{
    std::string longest(sizeof(sockaddr_un::sun_path) - 1U, 'p');
    config.SocketPath = longest.c_str();
    create();

    SolidSyslogChannel_Log(channel, &message);

    STRCMP_EQUAL(longest.c_str(), SocketFake_LastSendtoPath());
}

TEST(SolidSyslogPosixChannel, ASocketThatCannotBeOpenedIsReportedWithItsErrnoAndGivesAChannelThatCarriesNothing)
{
    SocketFake_SetSocketFails(true);
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogChannel* refused = SolidSyslogPosixChannel_Create(&config);
    SolidSyslogChannel_Log(refused, &message);

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogPosixChannelErrorSource,
        SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED,
        SOLIDSYSLOG_CHANNEL_ERROR_SOCKET_FAILED,
        ENFILE
    );
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogPosixChannel, ASocketThatCannotBeOpenedLeavesItsSlotFree)
{
    SocketFake_SetSocketFails(true);
    for (size_t i = 0; i < SOLIDSYSLOG_CHANNEL_POOL_SIZE; i++)
    {
        (void) SolidSyslogPosixChannel_Create(&config);
    }
    SocketFake_SetSocketFails(false);
    ErrorHandlerFake_Install(nullptr);

    create();
    SolidSyslogChannel_Log(channel, &message);

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
    CALLED_FAKE(SocketFake_Sendto, ONCE);
}

TEST(SolidSyslogPosixChannel, CreateFromAnExhaustedPoolIsReportedAndGivesAChannelThatCarriesNothing)
{
    for (auto& each : pooled)
    {
        each = SolidSyslogPosixChannel_Create(&config);
    }
    ErrorHandlerFake_Install(nullptr);

    struct SolidSyslogChannel* overflow = SolidSyslogPosixChannel_Create(&config);
    SolidSyslogChannel_Log(overflow, &message);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogPosixChannelErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_CHANNEL_ERROR_POOL_EXHAUSTED
    );
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogPosixChannel, DestroyClosesTheSocket)
{
    create();
    int fd = SocketFake_SocketFd();

    SolidSyslogPosixChannel_Destroy(channel);
    channel = nullptr;

    CALLED_FAKE(SocketFake_Close, ONCE);
    LONGS_EQUAL(fd, SocketFake_LastClosedFd());
}

TEST(SolidSyslogPosixChannel, WhatIsLoggedThroughADestroyedChannelIsDropped)
{
    create();
    SolidSyslogPosixChannel_Destroy(channel);

    SolidSyslogChannel_Log(channel, &message);
    channel = nullptr;

    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(SolidSyslogPosixChannel, DestroyOfAHandleThePoolDoesNotHoldIsReported)
{
    struct SolidSyslogChannel stranger = {};
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogPosixChannel_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixChannelErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogPosixChannel, DestroyingAChannelTwiceReportsTheSecond)
{
    create();
    SolidSyslogPosixChannel_Destroy(channel);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogPosixChannel_Destroy(channel);

    channel = nullptr;
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogPosixChannelErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogPosixChannel, TheErrorSourceNamesItsDetailsThroughChannelErrors)
{
    STRCMP_EQUAL("PosixChannel", SolidSyslogPosixChannelErrorSource.Name);
    POINTERS_EQUAL(SolidSyslogChannelErrors_Name, SolidSyslogPosixChannelErrorSource.DetailName);
}
