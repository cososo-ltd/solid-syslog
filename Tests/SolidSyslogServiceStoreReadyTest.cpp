/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <stdint.h>

#include "CppUTest/TestHarness.h"
#include "SenderFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogBuffer.h"
#include "SolidSyslogCircularBuffer.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogNullMutex.h"
#include "SolidSyslogPrival.h"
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

/* A circular buffer feeding a sender over a store that keeps records, with the
 * gate wired to a flag that starts ready. */
// clang-format off
TEST_GROUP(SolidSyslogServiceStoreReady)
{
    struct SolidSyslog*       solidSyslog    = nullptr;
    struct SolidSyslogSender* fakeSender     = nullptr;
    struct SolidSyslogBuffer* circularBuffer = nullptr;
    struct SolidSyslogStore*  fakeStore      = nullptr;
    bool ready = true;

    void setup() override
    {
        static uint8_t bufferRing[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES(4)];

        fakeSender     = SenderFake_Create();
        fakeStore      = StoreFake_Create();
        circularBuffer = SolidSyslogCircularBuffer_Create(
            SolidSyslogNullMutex_Get(), bufferRing, sizeof(bufferRing), nullptr, nullptr);
        SolidSyslogConfig config = {};
        config.Buffer            = circularBuffer;
        config.Sender            = fakeSender;
        config.Store             = fakeStore;
        config.IsStoreReady      = IsReady;
        config.StoreReadyContext = &ready;
        solidSyslog = SolidSyslog_Create(&config);
    }

    void teardown() override
    {
        SolidSyslog_Destroy(solidSyslog);
        SolidSyslogCircularBuffer_Destroy(circularBuffer);
        SenderFake_Destroy(fakeSender);
        StoreFake_Destroy();
    }

    void Log() const
    {
        struct SolidSyslogMessage message = {};
        message.Facility  = SOLIDSYSLOG_FACILITY_LOCAL0;
        message.Severity  = SOLIDSYSLOG_SEVERITY_INFORMATIONAL;
        message.MessageId = "boot";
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
