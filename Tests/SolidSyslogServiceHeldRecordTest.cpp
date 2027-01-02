/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "DiscardPolicyAnswer.h"
#include "BufferFake.h"
#include "CppUTest/TestHarness.h"
#include "ErrorHandlerFake.h"
#include "FileFake.h"
#include "SenderFake.h"
#include "SolidSyslog.h"
#include "SolidSyslogBlockStore.h"
#include "SolidSyslogBlockStoreErrors.h"
#include "SolidSyslogBuffer.h"
#include "SolidSyslogBufferCategories.h"
#include "SolidSyslogCircularBuffer.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogDiscardPolicy.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrors.h"
#include "SolidSyslogFileBlockDevice.h"
#include "SolidSyslogLoggerCategories.h"
#include "SolidSyslogNullMutex.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogServiceStatus.h"
#include "SolidSyslogStore.h"
#include "SolidSyslogStoreCategories.h"
#include "SolidSyslogTunables.h"
#include "StoreFake.h"
#include "TestUtils.h"

using namespace CososoTesting;

class TEST_SolidSyslogServiceHeldRecordFrozenStore_NothingIsLostAcrossAnOutageWithAFrozenStore_Test;
class TEST_SolidSyslogServiceHeldRecord_NothingIsLostAcrossAnOutageOfSeveralPasses_Test;
class TEST_SolidSyslogServiceHeldRecord_ServiceDoesNotReadTheBufferWhileItHoldsARecord_Test;
struct SolidSyslogBlockDevice;
struct SolidSyslogBuffer;
struct SolidSyslogFile;
struct SolidSyslogSender;
struct SolidSyslogStore;

/* The record at the head of the buffer, read out of it. */
#define CHECK_BUFFER_NEXT(expected, length)                                                  \
    {                                                                                        \
        char next[64];                                                                       \
        size_t nextLength = 0U;                                                              \
        CHECK_TRUE(SolidSyslogBuffer_Read(circularBuffer, next, sizeof(next), &nextLength)); \
        LONGS_EQUAL((length), nextLength);                                                   \
        MEMCMP_EQUAL((expected), next, (length));                                            \
    }

#define CHECK_BUFFER_EMPTY()                                                                  \
    {                                                                                         \
        char next[64];                                                                        \
        size_t nextLength = 0U;                                                               \
        CHECK_FALSE(SolidSyslogBuffer_Read(circularBuffer, next, sizeof(next), &nextLength)); \
    }

/* After a two-pass outage, the two failed attempts and three deliveries, the
 * last of them the third record, with nothing left in the buffer. */
#define CHECK_ALL_THREE_DELIVERED()                                       \
    {                                                                     \
        CALLED_FAKE_ON(SenderFake_Send, fakeSender, 5);                   \
        STRCMP_EQUAL("third", SenderFake_LastBufferAsString(fakeSender)); \
        CHECK_BUFFER_EMPTY();                                             \
    }

/* One failed attempt, then a retry that sent the record expected. */
#define CHECK_RETRY_SENT(sender, expected)                               \
    {                                                                    \
        CALLED_FAKE_ON(SenderFake_Send, (sender), TWICE);                \
        STRCMP_EQUAL((expected), SenderFake_LastBufferAsString(sender)); \
    }

/* Shared fixture - a CircularBuffer feeding a SenderFake, with the store left
 * to each group. Service over a store that keeps nothing sends a buffered
 * record directly, and holds one the sender refuses for the next pass. */
// clang-format off
TEST_BASE(ServiceHeldRecordBase)
{
    struct SolidSyslog*       solidSyslog    = nullptr;
    struct SolidSyslogSender* fakeSender     = nullptr;
    struct SolidSyslogBuffer* circularBuffer = nullptr;

    void setupPipeline()
    {
        static uint8_t bufferRing[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES(4)];

        fakeSender     = SenderFake_Create();
        circularBuffer = SolidSyslogCircularBuffer_Create(
            SolidSyslogNullMutex_Get(), bufferRing, sizeof(bufferRing), nullptr, nullptr);
    }

    void teardownPipeline() const
    {
        SolidSyslog_Destroy(solidSyslog);
        SolidSyslogCircularBuffer_Destroy(circularBuffer);
        SenderFake_Destroy(fakeSender);
    }

    void CreateOver(struct SolidSyslogStore* store)
    {
        SolidSyslogConfig config = {};
        config.Buffer            = circularBuffer;
        config.Sender            = fakeSender;
        config.Store             = store;
        solidSyslog = SolidSyslog_Create(&config);
    }

    void ServiceWhileTheSenderIsDown() const
    {
        SenderFake_FailNextSend(fakeSender);
        SolidSyslog_Service(solidSyslog);
    }

    /* Three records logged, then two passes with the sender down: the first
     * is held, the other two wait in the buffer. */
    void LogThreeAcrossATwoPassOutage() const
    {
        SolidSyslogBuffer_Write(circularBuffer, "first", 5);
        SolidSyslogBuffer_Write(circularBuffer, "second", 6);
        SolidSyslogBuffer_Write(circularBuffer, "third", 5);
        ServiceWhileTheSenderIsDown();
        ServiceWhileTheSenderIsDown();
    }
};

TEST_GROUP_BASE(SolidSyslogServiceHeldRecord, ServiceHeldRecordBase)
{
    void setup() override
    {
        setupPipeline();
        CreateOver(SolidSyslogNullStore_Get());
    }

    void teardown() override
    {
        teardownPipeline();
    }
};

/* A BlockStore whose device fails on its first open freezes, and from then on
 * keeps nothing - the case S43.01 leaves a device fault in. */
TEST_GROUP_BASE(SolidSyslogServiceHeldRecordFrozenStore, ServiceHeldRecordBase)
{
    struct FileFakeStorage         storage = {};
    struct SolidSyslogFile*        file    = nullptr;
    struct SolidSyslogBlockDevice* device  = nullptr;
    struct SolidSyslogStore*       store   = nullptr;

    void setup() override
    {
        setupPipeline();
        file   = FileFake_Create(&storage);
        device = SolidSyslogFileBlockDevice_Create(
            file, "/tmp/test_store", 2U * static_cast<size_t>(SOLIDSYSLOG_MAX_MESSAGE_SIZE + 5U + SOLIDSYSLOG_MAX_INTEGRITY_SIZE));

        struct SolidSyslogBlockStoreConfig config = {};
        config.BlockDevice   = device;
        config.MaxBlocks     = 2U;
        FileFake_FailNextOpen(file);
        store = SolidSyslogBlockStore_Create(&config);
        /* The store opens its device, and freezes on it, at its first use. */
        (void) SolidSyslogStore_HasUnsent(store);
        CreateOver(store);
        /* The first pass reports the freeze; making it here leaves each test
         * with nothing waiting but what it logs. */
        SolidSyslog_Service(solidSyslog);
        SenderFake_Reset(fakeSender);
    }

    void teardown() override
    {
        teardownPipeline();
        SolidSyslogBlockStore_Destroy(store);
        SolidSyslogFileBlockDevice_Destroy(device);
        FileFake_Destroy();
    }
};

/* A second instance from the pool, with a buffer and sender of its own, so
 * that each instance can hold a record at the same time. */
TEST_GROUP_BASE(SolidSyslogServiceHeldRecordTwoInstances, ServiceHeldRecordBase)
{
    struct SolidSyslog*       other       = nullptr;
    struct SolidSyslogSender* otherSender = nullptr;
    struct SolidSyslogBuffer* otherBuffer = nullptr;

    void setup() override
    {
        setupPipeline();
        CreateOver(SolidSyslogNullStore_Get());
        otherSender = SenderFake_Create();
        otherBuffer = BufferFake_Create();

        SolidSyslogConfig config = {};
        config.Buffer            = otherBuffer;
        config.Sender            = otherSender;
        config.Store             = SolidSyslogNullStore_Get();
        other = SolidSyslog_Create(&config);
    }

    void teardown() override
    {
        SolidSyslog_Destroy(other);
        BufferFake_Destroy();
        SenderFake_Destroy(otherSender);
        teardownPipeline();
    }

    void OtherHoldsARecordForADownSender() const
    {
        SolidSyslogBuffer_Write(otherBuffer, "other", 5);
        SenderFake_FailNextSend(otherSender);
        SolidSyslog_Service(other);
    }
};

// clang-format on

TEST(SolidSyslogServiceHeldRecord, ServiceReturnsBlockedWhenADirectSendFails)
{
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    SenderFake_FailNextSend(fakeSender);

    LONGS_EQUAL(SOLIDSYSLOG_SERVICE_BLOCKED, SolidSyslog_Service(solidSyslog));
}

TEST(SolidSyslogServiceHeldRecord, ServiceDoesNotReadTheBufferWhileItHoldsARecord)
{
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    SolidSyslogBuffer_Write(circularBuffer, "second", 6);

    ServiceWhileTheSenderIsDown();

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, ONCE);
    CHECK_BUFFER_NEXT("second", 6);
}

TEST(SolidSyslogServiceHeldRecord, ServiceRetriesTheHeldRecordBeforeReadingTheBuffer)
{
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    SolidSyslogBuffer_Write(circularBuffer, "second", 6);
    ServiceWhileTheSenderIsDown();

    ServiceWhileTheSenderIsDown();

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, TWICE);
    STRCMP_EQUAL("first", SenderFake_LastBufferAsString(fakeSender));
}

TEST(SolidSyslogServiceHeldRecord, ServiceDeliversTheHeldRecordThenTheBufferOnceTheSenderRecovers)
{
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    SolidSyslogBuffer_Write(circularBuffer, "second", 6);
    ServiceWhileTheSenderIsDown();

    SolidSyslog_Service(solidSyslog);

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, THRICE);
    STRCMP_EQUAL("second", SenderFake_LastBufferAsString(fakeSender));
}

TEST(SolidSyslogServiceHeldRecord, ServiceReturnsIdleOnceTheHeldRecordIsSentAndNothingWaits)
{
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    ServiceWhileTheSenderIsDown();

    LONGS_EQUAL(SOLIDSYSLOG_SERVICE_IDLE, SolidSyslog_Service(solidSyslog));
}

TEST(SolidSyslogServiceHeldRecord, NothingIsLostAcrossAnOutageOfSeveralPasses)
{
    LogThreeAcrossATwoPassOutage();

    SolidSyslog_Service(solidSyslog);

    CHECK_ALL_THREE_DELIVERED();
}

TEST(SolidSyslogServiceHeldRecord, DestroyDropsAHeldRecord)
{
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    ServiceWhileTheSenderIsDown();

    SolidSyslog_Destroy(solidSyslog);
    CreateOver(SolidSyslogNullStore_Get());
    SolidSyslog_Service(solidSyslog);

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, ONCE);
}

TEST(SolidSyslogServiceHeldRecord, ServiceDoesNotHoldARecordTheStoreRefused)
{
    struct SolidSyslogStore* fakeStore = StoreFake_Create();
    SolidSyslog_Destroy(solidSyslog);
    CreateOver(fakeStore);
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    SolidSyslogBuffer_Write(circularBuffer, "second", 6);
    StoreFake_FailNextWrite();

    SolidSyslog_Service(solidSyslog);

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, ONCE);
    STRCMP_EQUAL("second", SenderFake_LastBufferAsString(fakeSender));
    StoreFake_Destroy();
}

TEST(SolidSyslogServiceHeldRecordFrozenStore, NothingIsLostAcrossAnOutageWithAFrozenStore)
{
    LogThreeAcrossATwoPassOutage();

    SolidSyslog_Service(solidSyslog);

    CHECK_ALL_THREE_DELIVERED();
}

/* At pool size 1 the second Create gets the fallback, which never holds a
 * record, so the test exits rather than being compiled out. */
TEST(SolidSyslogServiceHeldRecordTwoInstances, EachInstanceHoldsItsOwnRecord)
{
    if (SOLIDSYSLOG_POOL_SIZE < 2U)
    {
        UT_PRINT("Pool size < 2 - two held records only observable under tunable-override-debug");
        TEST_EXIT;
    }
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    ServiceWhileTheSenderIsDown();
    OtherHoldsARecordForADownSender();

    SolidSyslog_Service(solidSyslog);
    SolidSyslog_Service(other);

    CHECK_RETRY_SENT(fakeSender, "first");
    CHECK_RETRY_SENT(otherSender, "other");
}

static enum SolidSyslogDiscardPolicy AnswersHalt(void* context)
{
    (void) context;
    return SOLIDSYSLOG_DISCARD_POLICY_HALT;
}

static int bufferFullHaltCount;

/* The ring reports its own evictions under the same category, so Service's
 * reports are told apart by their source. */
static int HeldRecordDropReports()
{
    int count = 0;
    for (int index = 0; index < ErrorHandlerFake_HandleCallCount(); index++)
    {
        if (ErrorHandlerFake_SourceAt(index) == &SolidSyslogLoggerErrorSource)
        {
            count++;
        }
    }
    return count;
}

static void CountBufferFullHalt(void* context)
{
    (void) context;
    bufferFullHaltCount++;
}

/* Service holds "first" for a sender that is down while the ring fills behind
 * it, and the one policy, on the logger and on the ring, says what happens to
 * the record Service holds. The 16-byte ring holds "second" (8 bytes framed)
 * and "third" (7), so "forth" (7) finds no room; under Oldest it costs
 * "second" alone, since 7 bytes wrap into the 8 that frees. */
// clang-format off
TEST_GROUP(SolidSyslogServiceHeldRecordBufferFull)
{
    struct SolidSyslog*           solidSyslog = nullptr;
    struct SolidSyslogSender*     fakeSender  = nullptr;
    struct SolidSyslogBuffer*     ring        = nullptr;
    uint8_t                       ringBytes[16] = {};
    enum SolidSyslogDiscardPolicy policy      = SOLIDSYSLOG_DISCARD_POLICY_OLDEST;

    void setup() override
    {
        fakeSender = SenderFake_Create();
        ring       = SolidSyslogCircularBuffer_Create(
            SolidSyslogNullMutex_Get(), ringBytes, sizeof(ringBytes), AnswersConfiguredPolicy, &policy);

        SolidSyslogConfig config    = {};
        config.Buffer               = ring;
        config.Sender               = fakeSender;
        config.Store                = SolidSyslogNullStore_Get();
        config.GetDiscardPolicy     = AnswersConfiguredPolicy;
        config.DiscardPolicyContext = &policy;
        config.OnHalt               = CountBufferFullHalt;
        solidSyslog = SolidSyslog_Create(&config);
        bufferFullHaltCount = 0;
    }

    void teardown() override
    {
        SolidSyslog_SetErrorHandler(nullptr, nullptr);
        SolidSyslog_Destroy(solidSyslog);
        SolidSyslogCircularBuffer_Destroy(ring);
        SenderFake_Destroy(fakeSender);
    }

    void HoldFirstForADownSender() const
    {
        SolidSyslogBuffer_Write(ring, "first", 5);
        SenderFake_FailNextSend(fakeSender);
        SolidSyslog_Service(solidSyslog);
    }

    /* Two fit; the third finds the ring full, and the ring applies the policy. */
    void FillTheRingBehindIt() const
    {
        SolidSyslogBuffer_Write(ring, "second", 6);
        SolidSyslogBuffer_Write(ring, "third", 5);
        SolidSyslogBuffer_Write(ring, "forth", 5);
    }

    void HoldFirstWithTheRingFullBehindIt() const
    {
        HoldFirstForADownSender();
        FillTheRingBehindIt();
    }
};

// clang-format on

TEST(SolidSyslogServiceHeldRecordBufferFull, UnderOldestTheHeldRecordIsDroppedAndTheBufferHeadTakenInstead)
{
    HoldFirstWithTheRingFullBehindIt();

    SolidSyslog_Service(solidSyslog);

    /* The failed attempt, the report of the loss, then "third" and "forth":
     * "first" went, as did "second" when the ring made room. */
    CALLED_FAKE_ON(SenderFake_Send, fakeSender, 4);
    STRCMP_EQUAL("forth", SenderFake_LastBufferAsString(fakeSender));
}

TEST(SolidSyslogServiceHeldRecordBufferFull, UnderOldestDroppingTheHeldRecordIsReportedAsRecordsLost)
{
    HoldFirstWithTheRingFullBehindIt();
    ErrorHandlerFake_Install(nullptr);

    SolidSyslog_Service(solidSyslog);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogLoggerErrorSource,
        SOLIDSYSLOG_CAT_BUFFER_RECORDS_LOST,
        SOLIDSYSLOG_ERROR_HELD_RECORD_DROPPED
    );
}

TEST(SolidSyslogServiceHeldRecordBufferFull, ARunOfDroppedHeldRecordsIsReportedOnce)
{
    HoldFirstWithTheRingFullBehindIt();
    ErrorHandlerFake_Install(nullptr);
    SenderFake_FailSendAfter(fakeSender, 1);
    SolidSyslog_Service(solidSyslog); /* drops "first", sends its report, holds "third" */
    FillTheRingBehindIt();

    SenderFake_FailNextSend(fakeSender);
    SolidSyslog_Service(solidSyslog); /* drops "third" */

    LONGS_EQUAL(1, HeldRecordDropReports());
}

TEST(SolidSyslogServiceHeldRecordBufferFull, AHeldRecordDealtWithEndsTheRunSoTheNextDropIsReportedAgain)
{
    HoldFirstWithTheRingFullBehindIt();
    ErrorHandlerFake_Install(nullptr);
    SolidSyslog_Service(solidSyslog); /* drops "first", delivers the rest */
    HoldFirstWithTheRingFullBehindIt();

    SolidSyslog_Service(solidSyslog);

    LONGS_EQUAL(2, HeldRecordDropReports());
}

TEST(SolidSyslogServiceHeldRecordBufferFull, UnderOldestTheHeldRecordIsKeptWhileTheBufferHasRoom)
{
    HoldFirstForADownSender();
    SolidSyslogBuffer_Write(ring, "second", 6);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslog_Service(solidSyslog);

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, THRICE);
    STRCMP_EQUAL("second", SenderFake_LastBufferAsString(fakeSender));
    CALLED_FAKE(ErrorHandlerFake_Handle, 0);
}

TEST(SolidSyslogServiceHeldRecordBufferFull, UnderNewestTheHeldRecordIsKept)
{
    policy = SOLIDSYSLOG_DISCARD_POLICY_NEWEST;
    HoldFirstWithTheRingFullBehindIt();

    SolidSyslog_Service(solidSyslog);

    /* The failed attempt, then "first", the report that the ring refused
     * "forth", then "second" and "third". */
    CALLED_FAKE_ON(SenderFake_Send, fakeSender, 5);
    STRCMP_EQUAL("third", SenderFake_LastBufferAsString(fakeSender));
}

TEST(SolidSyslogServiceHeldRecordBufferFull, UnderHaltServiceHaltsWithoutSendingTheHeldRecord)
{
    policy = SOLIDSYSLOG_DISCARD_POLICY_HALT;
    HoldFirstWithTheRingFullBehindIt();

    LONGS_EQUAL(SOLIDSYSLOG_SERVICE_HALTED, SolidSyslog_Service(solidSyslog));

    CALLED_FAKE_ON(SenderFake_Send, fakeSender, ONCE);
    LONGS_EQUAL(1, bufferFullHaltCount);
}

TEST(SolidSyslogServiceHeldRecordBufferFull, AHaltOnAFullBufferIsRaisedAsAnEvent)
{
    policy = SOLIDSYSLOG_DISCARD_POLICY_HALT;
    HoldFirstWithTheRingFullBehindIt();
    ErrorHandlerFake_Install(nullptr);

    SolidSyslog_Service(solidSyslog);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogLoggerErrorSource,
        SOLIDSYSLOG_CAT_LOGGER_HALTED,
        SOLIDSYSLOG_ERROR_HALTED_BUFFER_FULL
    );
}

TEST(SolidSyslogServiceHeldRecordBufferFull, UnderHaltTheHeldRecordIsRetriedOnceThePolicyChanges)
{
    policy = SOLIDSYSLOG_DISCARD_POLICY_HALT;
    HoldFirstWithTheRingFullBehindIt();
    SolidSyslog_Service(solidSyslog);

    policy = SOLIDSYSLOG_DISCARD_POLICY_NEWEST;
    SolidSyslog_Service(solidSyslog);

    /* The failed attempt, then "first", the reports that the ring refused
     * "forth" and that the logger halted, then "second" and "third". */
    CALLED_FAKE_ON(SenderFake_Send, fakeSender, 6);
    STRCMP_EQUAL("third", SenderFake_LastBufferAsString(fakeSender));
}

/* The sender takes "first" and then refuses, so the last thing offered to it is
 * the first report made once the halt lifts: the loss that caused the halt. */
TEST(SolidSyslogServiceHeldRecordBufferFull, OnceTheHaltLiftsTheLossThatCausedItIsReportedFirst)
{
    policy = SOLIDSYSLOG_DISCARD_POLICY_HALT;
    HoldFirstWithTheRingFullBehindIt();
    SolidSyslog_Service(solidSyslog);

    policy = SOLIDSYSLOG_DISCARD_POLICY_NEWEST;
    SenderFake_FailSendAfter(fakeSender, 1);
    SolidSyslog_Service(solidSyslog);

    CHECK(strstr(SenderFake_LastBufferAsString(fakeSender), "category=\"BUFFER_RECORDS_LOST\"") != nullptr);
}

/* One send later, the last thing offered is the second report: the halt. */
TEST(SolidSyslogServiceHeldRecordBufferFull, OnceTheHaltLiftsTheHaltIsReportedAfterTheLossThatCausedIt)
{
    policy = SOLIDSYSLOG_DISCARD_POLICY_HALT;
    HoldFirstWithTheRingFullBehindIt();
    SolidSyslog_Service(solidSyslog);

    policy = SOLIDSYSLOG_DISCARD_POLICY_NEWEST;
    SenderFake_FailSendAfter(fakeSender, 2);
    SolidSyslog_Service(solidSyslog);

    CHECK(strstr(SenderFake_LastBufferAsString(fakeSender), "category=\"LOGGER_HALTED\"") != nullptr);
}

static int haltOrder;
static int thresholdOrder;
static bool refusalReportedBeforeHalt;
static bool haltRaisedBeforeHalt;
static int nextOrder;

static bool WasRaised(uint16_t category, int32_t detail)
{
    bool raised = false;
    for (int index = 0; index < ErrorHandlerFake_HandleCallCount(); index++)
    {
        raised = raised ||
                 ((ErrorHandlerFake_CategoryAt(index) == category) && (ErrorHandlerFake_DetailAt(index) == detail));
    }
    return raised;
}

static void NoteHalt(void* context)
{
    (void) context;
    haltOrder = ++nextOrder;
    refusalReportedBeforeHalt =
        WasRaised(SOLIDSYSLOG_CAT_STORE_RECORDS_LOST, SOLIDSYSLOG_BLOCK_STORE_ERROR_RECORD_REFUSED);
    haltRaisedBeforeHalt = WasRaised(SOLIDSYSLOG_CAT_LOGGER_HALTED, SOLIDSYSLOG_ERROR_HALTED_STORE_REFUSED);
}

static void NoteThresholdCrossed(void* context)
{
    (void) context;
    thresholdOrder = ++nextOrder;
}

// cppcheck-suppress constParameterCallback -- the signature is the store config's GetCapacityThreshold.
static size_t WholeStore(void* context)
{
    return *static_cast<const size_t*>(context);
}

/* A block store one record per block and two blocks deep, so the third record
 * Service drains into it is the one its policy refuses. What Service does on
 * that refusal under HALT is what these pin: the order the integrator hears
 * about it in. */
// clang-format off
TEST_GROUP_BASE(SolidSyslogServiceHaltOrdering, ServiceHeldRecordBase)
{
    static const size_t RECORD_OVERHEAD = 5;

    struct FileFakeStorage         storage   = {};
    struct SolidSyslogFile*        file      = nullptr;
    struct SolidSyslogBlockDevice* device    = nullptr;
    struct SolidSyslogStore*       store     = nullptr;
    size_t                         threshold = 0U;
    char                           maxMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};

    void setup() override
    {
        setupPipeline();
        memset(maxMsg, 'A', sizeof(maxMsg));
        file   = FileFake_Create(&storage);
        device = SolidSyslogFileBlockDevice_Create(file, "/tmp/test_store", SOLIDSYSLOG_MAX_MESSAGE_SIZE + RECORD_OVERHEAD);

        struct SolidSyslogBlockStoreConfig storeConfig = {};
        storeConfig.BlockDevice          = device;
        storeConfig.MaxBlocks            = 2U;
        storeConfig.GetDiscardPolicy     = AnswersHalt;
        storeConfig.GetCapacityThreshold = WholeStore;
        storeConfig.OnThresholdCrossed   = NoteThresholdCrossed;
        storeConfig.ThresholdContext     = &threshold;
        store     = SolidSyslogBlockStore_Create(&storeConfig);
        threshold = SolidSyslogStore_GetTotalBytes(store);

        SolidSyslogConfig config    = {};
        config.Buffer               = circularBuffer;
        config.Sender               = fakeSender;
        config.Store                = store;
        config.GetDiscardPolicy     = AnswersHalt;
        config.OnHalt               = NoteHalt;
        solidSyslog = SolidSyslog_Create(&config);

        nextOrder         = 0;
        haltOrder         = 0;
        thresholdOrder    = 0;
        refusalReportedBeforeHalt = false;
        haltRaisedBeforeHalt      = false;
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslog_SetErrorHandler(nullptr, nullptr);
        teardownPipeline();
        SolidSyslogBlockStore_Destroy(store);
        SolidSyslogFileBlockDevice_Destroy(device);
        FileFake_Destroy();
    }

    void LogThreeTheStoreCannotAllHold() const
    {
        SolidSyslogBuffer_Write(circularBuffer, maxMsg, sizeof(maxMsg));
        SolidSyslogBuffer_Write(circularBuffer, maxMsg, sizeof(maxMsg));
        SolidSyslogBuffer_Write(circularBuffer, maxMsg, sizeof(maxMsg));
    }
};

// clang-format on

/* An OnHalt that stops the device never returns, so the loss is reported
 * before it is called. */
TEST(SolidSyslogServiceHaltOrdering, TheRefusalIsReportedBeforeOnHaltIsCalled)
{
    LogThreeTheStoreCannotAllHold();

    SolidSyslog_Service(solidSyslog);

    CHECK(refusalReportedBeforeHalt);
}

/* The same holds for the halt itself: an OnHalt that never returns must not
 * cost the error handler the event. */
TEST(SolidSyslogServiceHaltOrdering, TheHaltIsRaisedBeforeOnHaltIsCalled)
{
    LogThreeTheStoreCannotAllHold();

    SolidSyslog_Service(solidSyslog);

    CHECK(haltRaisedBeforeHalt);
}

TEST(SolidSyslogServiceHaltOrdering, AHaltOnTheStoresRefusalIsRaisedAsAnEvent)
{
    LogThreeTheStoreCannotAllHold();

    SolidSyslog_Service(solidSyslog);

    CHECK_ERROR_EVENT(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogLoggerErrorSource,
        SOLIDSYSLOG_CAT_LOGGER_HALTED,
        SOLIDSYSLOG_ERROR_HALTED_STORE_REFUSED
    );
}

TEST(SolidSyslogServiceHaltOrdering, TheThresholdCallbackFiresBeforeOnHalt)
{
    LogThreeTheStoreCannotAllHold();

    SolidSyslog_Service(solidSyslog);

    CHECK(thresholdOrder > 0);
    CHECK(haltOrder > thresholdOrder);
}

/* A record held from one pass and refused on the next, by a store whose
 * policy halts: the refusal is where that pass stops. */
// clang-format off
TEST_GROUP_BASE(SolidSyslogServiceHeldRecordRefusedLater, ServiceHeldRecordBase)
{
    struct SolidSyslogStore* store = nullptr;

    void setup() override
    {
        setupPipeline();
        store = StoreFake_Create();
        StoreFake_SetTransient(true);
        SolidSyslogConfig config = {};
        config.Buffer            = circularBuffer;
        config.Sender            = fakeSender;
        config.Store             = store;
        config.GetDiscardPolicy  = AnswersHalt;
        solidSyslog = SolidSyslog_Create(&config);
    }

    void teardown() override
    {
        teardownPipeline();
        StoreFake_Destroy();
    }
};

// clang-format on

TEST(SolidSyslogServiceHeldRecordRefusedLater, TheRefusalOfAHeldRecordEndsThePassWithNothingReportedAfterIt)
{
    SolidSyslogBuffer_Write(circularBuffer, "first", 5);
    ServiceWhileTheSenderIsDown(); /* a transient store and a sender down: held */
    StoreFake_SetTransient(false);
    StoreFake_FailNextWrite(); /* refused, under Halt */

    LONGS_EQUAL(SOLIDSYSLOG_SERVICE_HALTED, SolidSyslog_Service(solidSyslog));

    LONGS_EQUAL(0, StoreFake_WriteCallCount(store)); /* no report reaches the store after the halt */
    CALLED_FAKE_ON(SenderFake_Send, fakeSender, ONCE);
}
