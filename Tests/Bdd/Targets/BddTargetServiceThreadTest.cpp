#include <stdint.h>

#include "BddTargetServiceThread.h"
#include "SolidSyslog.h"
#include "SolidSyslogCircularBuffer.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogEndpoint.h"
#include "SolidSyslogEndpointHost.h"
#include "SolidSyslogPosixResolver.h"
#include "SolidSyslogPosixAddress.h"
#include "SolidSyslogPosixDatagram.h"
#include "SolidSyslogUdpSender.h"
#include "SolidSyslogNullMutex.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogTunables.h"
#include "SocketFake.h"
#include "ClockFake.h"
#include "SolidSyslogPrival.h"
#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

static const char* const TEST_HOST = "syslog-ng";
static const uint16_t TEST_PORT = 5514;

static int SleepFakeCallCount;
static uint32_t lastSleepMs;
static volatile bool* sleepShutdownFlag;

static void SleepFake(uint32_t milliseconds)
{
    SleepFakeCallCount++;
    lastSleepMs = milliseconds;
    if (sleepShutdownFlag != nullptr)
    {
        *sleepShutdownFlag = true;
    }
}

static void BddTargetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    (void) context;
    SolidSyslogEndpointHost_String(endpoint->Host, TEST_HOST, SOLIDSYSLOG_MAX_HOST_SIZE);
    endpoint->Port = TEST_PORT;
}

static uint32_t BddTargetEndpointVersion(void* context) // NOLINT(modernize-use-trailing-return-type)
{
    (void) context;
    return 0;
}

// clang-format off
TEST_GROUP(BddTargetServiceThread)
{
    struct SolidSyslog*         solidSyslog = nullptr;
    struct SolidSyslogSender*   sender   = nullptr;
    struct SolidSyslogBuffer*   buffer   = nullptr;
    struct SolidSyslogStore*    store    = nullptr;
    struct SolidSyslogDatagram* datagram = nullptr;
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogAddress*  address  = nullptr;
    uint8_t                     bufferRing[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES(10)] = {};
    volatile bool               shutdown;

    void setup() override
    {
        SocketFake_Reset();
        ClockFake_Reset();
        ClockFake_SetTime(1743768600, 0);
        shutdown          = true;
        SleepFakeCallCount    = 0;
        lastSleepMs       = 0;
        sleepShutdownFlag = nullptr;

        resolver = SolidSyslogPosixResolver_Create();
        datagram = SolidSyslogPosixDatagram_Create();
        address  = SolidSyslogPosixAddress_Create();
        SolidSyslogUdpSenderConfig udpConfig = {
            resolver, datagram, address, BddTargetEndpoint, BddTargetEndpointVersion, nullptr};
        sender = SolidSyslogUdpSender_Create(&udpConfig);
        buffer = SolidSyslogCircularBuffer_Create(SolidSyslogNullMutex_Get(), bufferRing, sizeof(bufferRing), nullptr, nullptr);
        store  = SolidSyslogNullStore_Get();

        SolidSyslogConfig config =
            {buffer, sender, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, store, nullptr, 0, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
        solidSyslog = SolidSyslog_Create(&config);
    }

    void teardown() override
    {
        SolidSyslog_Destroy(solidSyslog);
        SolidSyslogCircularBuffer_Destroy(buffer);
        SolidSyslogUdpSender_Destroy(sender);
        SolidSyslogPosixAddress_Destroy(address);
        SolidSyslogPosixDatagram_Destroy(datagram);
        SolidSyslogPosixResolver_Destroy(resolver);
    }

    void Log() const
    {
        SolidSyslogMessage message = {SOLIDSYSLOG_FACILITY_LOCAL0, SOLIDSYSLOG_SEVERITY_INFORMATIONAL, nullptr, nullptr};
        SolidSyslog_Log(solidSyslog, &message);
    }
};

// clang-format on

TEST(BddTargetServiceThread, DoesNotSendWhenBufferEmpty)
{
    BddTargetServiceThread_Run(solidSyslog, &shutdown, SleepFake);
    CALLED_FAKE(SocketFake_Sendto, NEVER);
}

TEST(BddTargetServiceThread, YieldsOneMillisecondAfterEachServiceTick)
{
    shutdown = false;
    sleepShutdownFlag = &shutdown;

    BddTargetServiceThread_Run(solidSyslog, &shutdown, SleepFake);

    CALLED_FUNCTION(SleepFake, ONCE);
    UNSIGNED_LONGS_EQUAL(1, lastSleepMs);
}

TEST(BddTargetServiceThread, SkipsIdleYieldWhenServiceReportsWorkReady)
{
    shutdown = false;
    sleepShutdownFlag = &shutdown;
    Log();

    BddTargetServiceThread_Run(solidSyslog, &shutdown, SleepFake);

    CALLED_FUNCTION(SleepFake, ONCE);
    UNSIGNED_LONGS_EQUAL(0, lastSleepMs);
}

TEST(BddTargetServiceThread, BacksOffWhileARecordWaitsOnTheSender)
{
    shutdown = false;
    sleepShutdownFlag = &shutdown;
    SocketFake_SetSendtoFails(true);
    Log();

    BddTargetServiceThread_Run(solidSyslog, &shutdown, SleepFake);

    CALLED_FUNCTION(SleepFake, ONCE);
    UNSIGNED_LONGS_EQUAL(20, lastSleepMs);
}
