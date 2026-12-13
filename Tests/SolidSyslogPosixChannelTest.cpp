#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cstdint>
#include <cstring>
#include <sys/socket.h>

#include "ErrorHandlerFake.h"
#include "SocketFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogPosixChannel.h"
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
    WIRE_HEADER_BYTES = 19
};

// clang-format off
TEST_GROUP(SolidSyslogPosixChannel)
{
    struct SolidSyslogPosixChannelConfig config = {};
    struct SolidSyslogChannel* channel = nullptr;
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
    }

    void create()
    {
        channel = SolidSyslogPosixChannel_Create(&config);
    }

    [[nodiscard]] static const uint8_t* datagram()
    {
        return static_cast<const uint8_t*>(SocketFake_LastBuf());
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
        1,                      // version
        16,  0, 0, 0,           // facility local0
        6,   0, 0, 0,           // severity informational
        4,   0,                 // MSGID length
        3,   0,                 // APP-NAME length
        2,   0,                 // PROCID length
        0,   0,                 // structured data length
        5,   0,                 // MSG length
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
    LONGS_EQUAL(sizeof(sd) & 0xFFU, datagram()[15]);
    LONGS_EQUAL(sizeof(sd) >> 8U, datagram()[16]);
    LONGS_EQUAL(2, datagram()[17]);
    LONGS_EQUAL(0, datagram()[18]);
}
