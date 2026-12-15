/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <stdint.h>

#include "CppUTest/TestHarness.h"
#include "SenderFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogBuffer.h"
#include "SolidSyslogCaptureState.h"
#include "SolidSyslogCircularBuffer.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogDiscardPolicy.h"
#include "SolidSyslogNullMutex.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogServiceStatus.h"
#include "SolidSyslogStore.h"
#include "StoreFake.h"
#include "TestUtils.h"

using namespace CososoTesting;

struct SolidSyslogSender;
struct SolidSyslogBuffer;
struct SolidSyslogStore;

static bool IsReady(void* context)
{
    return *static_cast<bool*>(context);
}

static enum SolidSyslogCaptureState GetCapture(void* context)
{
    return *static_cast<enum SolidSyslogCaptureState*>(context);
}

static enum SolidSyslogDiscardPolicy GetPolicy(void* context)
{
    return *static_cast<enum SolidSyslogDiscardPolicy*>(context);
}

static void CountHalt(void* context)
{
    (*static_cast<int*>(context))++;
}

/* A circular buffer of four records feeding a sender over a store that keeps
 * records, with the gate wired to a flag that starts ready. The device
 * captures, and discards the oldest, until a test says otherwise. */
// clang-format off
TEST_GROUP(SolidSyslogServiceStoreReady)
{
    struct SolidSyslog*       solidSyslog    = nullptr;
    struct SolidSyslogSender* fakeSender     = nullptr;
    struct SolidSyslogBuffer* circularBuffer = nullptr;
    struct SolidSyslogStore*  fakeStore      = nullptr;
    bool ready = true;
    enum SolidSyslogCaptureState capture = SOLIDSYSLOG_CAPTURE_ON;
    enum SolidSyslogDiscardPolicy policy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST;
    int halts = 0;

    void setup() override
    {
        static uint8_t bufferRing[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES(4)];

        fakeSender     = SenderFake_Create();
        fakeStore      = StoreFake_Create();
        circularBuffer = SolidSyslogCircularBuffer_Create(
            SolidSyslogNullMutex_Get(), bufferRing, sizeof(bufferRing), GetPolicy, &policy);
        SolidSyslogConfig config = {};
        config.Buffer            = circularBuffer;
        config.Sender            = fakeSender;
        config.Store             = fakeStore;
        config.IsStoreReady      = IsReady;
        config.StoreReadyContext = &ready;
        config.GetCaptureState      = GetCapture;
        config.CaptureStateContext  = &capture;
        config.GetDiscardPolicy     = GetPolicy;
        config.DiscardPolicyContext = &policy;
        config.OnHalt               = CountHalt;
        config.HaltContext          = &halts;
        solidSyslog = SolidSyslog_Create(&config);
    }

    void teardown() override
    {
        SolidSyslog_Destroy(solidSyslog);
        SolidSyslogCircularBuffer_Destroy(circularBuffer);
        SenderFake_Destroy(fakeSender);
        StoreFake_Destroy();
    }

    void Log(const char* messageId = "boot") const
    {
        struct SolidSyslogMessage message = {};
        message.Facility  = SOLIDSYSLOG_FACILITY_LOCAL0;
        message.Severity  = SOLIDSYSLOG_SEVERITY_INFORMATIONAL;
        message.MessageId = messageId;
        message.Msg       = "boot";
        SolidSyslog_Log(solidSyslog, &message);
    }
};

// clang-format on

TEST(SolidSyslogServiceStoreReady, NotReadyNothingIsWrittenToTheStore)
{
    ready = false;
    Log();

    SolidSyslog_Service(solidSyslog);

    CALLED_FAKE_ON(StoreFake_Write, fakeStore, NEVER);
}

TEST(SolidSyslogServiceStoreReady, NotReadyARecordTheStoreHoldsIsNotSent)
{
    SenderFake_FailNextSend(fakeSender);
    Log();
    SolidSyslog_Service(solidSyslog);
    ready = false;

    SolidSyslog_Service(solidSyslog);

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, ONCE);
}

TEST(SolidSyslogServiceStoreReady, NotReadyNothingIsAskedOfTheStore)
{
    ready = false;
    Log();

    SolidSyslog_Service(solidSyslog);

    LONGS_EQUAL(0, StoreFake_CallCount(fakeStore));
}

TEST(SolidSyslogServiceStoreReady, NotReadyThePassIsBlockedWhateverIsWaiting)
{
    ready = false;

    LONGS_EQUAL(SOLIDSYSLOG_SERVICE_BLOCKED, SolidSyslog_Service(solidSyslog));
}

TEST(SolidSyslogServiceStoreReady, ReadyAgainTheRecordsLeaveInTheOrderTheyWereLogged)
{
    ready = false;
    Log("first");
    Log("second");
    SolidSyslog_Service(solidSyslog);
    ready = true;

    SolidSyslog_Service(solidSyslog);
    STRCMP_CONTAINS("first", SenderFake_LastBufferAsString(fakeSender));
    SolidSyslog_Service(solidSyslog);

    STRCMP_CONTAINS("second", SenderFake_LastBufferAsString(fakeSender));
    CALLED_FAKE_ON(SenderFake_Send, fakeSender, TWICE);
}

/* A store that has stopped retaining leaves a record the sender refused with
 * the logger, which offers it again on each pass. */
TEST(SolidSyslogServiceStoreReady, NotReadyARecordTheLoggerHoldsWaits)
{
    StoreFake_SetTransient(true);
    SenderFake_FailNextSend(fakeSender);
    Log();
    SolidSyslog_Service(solidSyslog);
    ready = false;

    SolidSyslog_Service(solidSyslog);

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, ONCE);
}

/* The discard of what was logged undecided is the pass's, and a pass held for
 * the store makes none. */
TEST(SolidSyslogServiceStoreReady, NotReadyADeviceFoundOffKeepsWhatItLoggedUndecided)
{
    capture = SOLIDSYSLOG_CAPTURE_UNDECIDED;
    Log();
    capture = SOLIDSYSLOG_CAPTURE_OFF;
    ready   = false;
    SolidSyslog_Service(solidSyslog);
    capture = SOLIDSYSLOG_CAPTURE_ON;
    ready   = true;

    SolidSyslog_Service(solidSyslog);

    CALLED_FAKE_ON(StoreFake_Write, fakeStore, ONCE);
}

TEST(SolidSyslogServiceStoreReady, NotReadyAFullBufferUnderHaltDoesNotHaltTheLogger)
{
    policy = SOLIDSYSLOG_DISCARD_POLICY_HALT;
    ready  = false;
    for (int logged = 0; logged < 6; logged++)
    {
        Log();
    }

    LONGS_EQUAL(SOLIDSYSLOG_SERVICE_BLOCKED, SolidSyslog_Service(solidSyslog));

    LONGS_EQUAL(0, halts);
}

TEST(SolidSyslogServiceStoreReady, NotReadyALoggerAlreadyHaltedStaysHalted)
{
    policy = SOLIDSYSLOG_DISCARD_POLICY_HALT;
    StoreFake_FailNextWrite();
    Log();
    SolidSyslog_Service(solidSyslog);
    ready = false;

    LONGS_EQUAL(SOLIDSYSLOG_SERVICE_HALTED, SolidSyslog_Service(solidSyslog));
}
