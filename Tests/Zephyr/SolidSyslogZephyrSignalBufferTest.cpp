#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/kernel.h>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogBuffer.h"
#include "SolidSyslogBufferDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullBuffer.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrSignalBuffer.h"
#include "SolidSyslogZephyrSignalBufferErrors.h"
#include "ZephyrSemFake.h"

namespace
{
struct InnerSpy
{
    struct SolidSyslogBuffer Base;
    unsigned WriteCount;
    const void* WrittenData;
    size_t WrittenSize;
    unsigned GivesSeenAtWrite;
    bool ReadResult;
    size_t ReadSize;
    void* ReadData;
    size_t ReadMaxSize;
    bool Full;
};

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables) -- one spy, reset in setup
InnerSpy innerSpy;

void InnerSpy_Write(struct SolidSyslogBuffer* base, const void* data, size_t size)
{
    (void) base;
    innerSpy.WriteCount++;
    innerSpy.WrittenData = data;
    innerSpy.WrittenSize = size;
    innerSpy.GivesSeenAtWrite = ZephyrSemFake_GiveCallCount();
}

bool InnerSpy_Read(struct SolidSyslogBuffer* base, void* data, size_t maxSize, size_t* bytesRead)
{
    (void) base;
    innerSpy.ReadData = data;
    innerSpy.ReadMaxSize = maxSize;
    *bytesRead = innerSpy.ReadSize;
    return innerSpy.ReadResult;
}

bool InnerSpy_IsFull(struct SolidSyslogBuffer* base)
{
    (void) base;
    return innerSpy.Full;
}
} // namespace

// clang-format off
TEST_GROUP(SolidSyslogZephyrSignalBuffer)
{
    struct k_sem              signal = {};
    struct SolidSyslogBuffer* buffer = nullptr;

    void setup() override
    {
        ZephyrSemFake_Reset();
        innerSpy = {};
        innerSpy.Base.Write = InnerSpy_Write;
        innerSpy.Base.Read = InnerSpy_Read;
        innerSpy.Base.IsFull = InnerSpy_IsFull;
        buffer = SolidSyslogZephyrSignalBuffer_Create(&innerSpy.Base, &signal);
    }

    void teardown() override
    {
        SolidSyslogZephyrSignalBuffer_Destroy(buffer);
    }
};

// clang-format on

TEST(SolidSyslogZephyrSignalBuffer, WriteReachesTheInnerBufferOnce)
{
    SolidSyslogBuffer_Write(buffer, "hello", 5);

    LONGS_EQUAL(1, innerSpy.WriteCount);
}

TEST(SolidSyslogZephyrSignalBuffer, WriteHandsTheInnerBufferTheRecord)
{
    const char record[] = "hello";

    SolidSyslogBuffer_Write(buffer, record, 5);

    POINTERS_EQUAL(record, innerSpy.WrittenData);
    LONGS_EQUAL(5, innerSpy.WrittenSize);
}

TEST(SolidSyslogZephyrSignalBuffer, WriteGivesTheSemaphoreCreateWasHandedOnce)
{
    SolidSyslogBuffer_Write(buffer, "hello", 5);

    CALLED_FAKE(ZephyrSemFake_Give, ONCE);
    POINTERS_EQUAL(&signal, ZephyrSemFake_LastGiven());
}

TEST(SolidSyslogZephyrSignalBuffer, TheSemaphoreIsGivenOnlyOnceTheRecordIsInTheInnerBuffer)
{
    SolidSyslogBuffer_Write(buffer, "hello", 5);

    LONGS_EQUAL(0, innerSpy.GivesSeenAtWrite);
}

TEST(SolidSyslogZephyrSignalBuffer, ReadAnswersWhatTheInnerBufferAnswers)
{
    innerSpy.ReadResult = true;
    innerSpy.ReadSize = 7;
    char data[16] = {};
    size_t bytesRead = 0;

    bool read = SolidSyslogBuffer_Read(buffer, data, sizeof(data), &bytesRead);

    CHECK_TRUE(read);
    LONGS_EQUAL(7, bytesRead);
    POINTERS_EQUAL(data, innerSpy.ReadData);
    LONGS_EQUAL(sizeof(data), innerSpy.ReadMaxSize);
}

TEST(SolidSyslogZephyrSignalBuffer, ReadGivesNothing)
{
    char data[16] = {};
    size_t bytesRead = 0;

    (void) SolidSyslogBuffer_Read(buffer, data, sizeof(data), &bytesRead);

    CALLED_FAKE(ZephyrSemFake_Give, NEVER);
}

TEST(SolidSyslogZephyrSignalBuffer, IsFullWhenTheInnerBufferIs)
{
    innerSpy.Full = true;

    CHECK_TRUE(SolidSyslogBuffer_IsFull(buffer));
}

TEST(SolidSyslogZephyrSignalBuffer, ADestroyedBufferReachesNeitherTheInnerBufferNorTheSemaphore)
{
    SolidSyslogZephyrSignalBuffer_Destroy(buffer);

    SolidSyslogBuffer_Write(buffer, "hello", 5);
    buffer = SolidSyslogZephyrSignalBuffer_Create(&innerSpy.Base, &signal);

    LONGS_EQUAL(0, innerSpy.WriteCount);
    CALLED_FAKE(ZephyrSemFake_Give, NEVER);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrSignalBufferPool)
{
    struct SolidSyslogBuffer  inner                                        = {};
    struct k_sem              signal                                       = {};
    struct SolidSyslogBuffer* pooled[SOLIDSYSLOG_SIGNAL_BUFFER_POOL_SIZE] = {};
    struct SolidSyslogBuffer* overflow                                     = nullptr;

    void setup() override
    {
        ZephyrSemFake_Reset();
    }

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrSignalBuffer_Destroy(handle);
            }
        }
        if (overflow != nullptr)
        {
            SolidSyslogZephyrSignalBuffer_Destroy(overflow);
        }
        ConfigLockFake_Uninstall();
    }

    [[nodiscard]] struct SolidSyslogBuffer* MakeBuffer()
    {
        return SolidSyslogZephyrSignalBuffer_Create(&inner, &signal);
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = MakeBuffer();
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrSignalBufferPool, FillingPoolThenOverflowReturnsDistinctFallback)
{
    FillPool();

    overflow = MakeBuffer();

    CHECK_IS_FALLBACK(overflow, pooled);
}

TEST(SolidSyslogZephyrSignalBufferPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = MakeBuffer();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrSignalBufferErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrSignalBufferPool, FallbackWriteAndReadAreNoOps)
{
    FillPool();
    overflow = MakeBuffer();

    SolidSyslogBuffer_Write(overflow, "hello", 5);

    char readBuffer[16] = {};
    size_t bytesRead = 99;
    CHECK_FALSE(SolidSyslogBuffer_Read(overflow, readBuffer, sizeof(readBuffer), &bytesRead));
    LONGS_EQUAL(0, bytesRead);
    CALLED_FAKE(ZephyrSemFake_Give, NEVER);
}

TEST(SolidSyslogZephyrSignalBufferPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = MakeBuffer();

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrSignalBufferPool, CreateLocksOncePerSlotProbedWhenPoolIsFull)
{
    FillPool();
    ConfigLockFake_Install();

    overflow = MakeBuffer();

    LONGS_EQUAL(SOLIDSYSLOG_SIGNAL_BUFFER_POOL_SIZE, ConfigLockFake_LockCallCount());
    LONGS_EQUAL(SOLIDSYSLOG_SIGNAL_BUFFER_POOL_SIZE, ConfigLockFake_UnlockCallCount());
}

TEST(SolidSyslogZephyrSignalBufferPool, DestroyOfPooledHandleLocksOnce)
{
    pooled[0] = MakeBuffer();
    ConfigLockFake_Install();

    SolidSyslogZephyrSignalBuffer_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrSignalBufferPool, DestroyOfUnknownHandleDoesNotLock)
{
    ConfigLockFake_Install();
    struct SolidSyslogBuffer stranger = {};

    SolidSyslogZephyrSignalBuffer_Destroy(&stranger);

    CALLED_FAKE(ConfigLockFake_Lock, NEVER);
    CALLED_FAKE(ConfigLockFake_Unlock, NEVER);
}

TEST(SolidSyslogZephyrSignalBufferPool, DestroyOfUnknownHandleReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogBuffer stranger = {};

    SolidSyslogZephyrSignalBuffer_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrSignalBufferErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrSignalBufferPool, DestroyingAHandleTwiceReportsTheSecond)
{
    pooled[0] = MakeBuffer();
    SolidSyslogZephyrSignalBuffer_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrSignalBuffer_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrSignalBufferErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrSignalBufferPool, CreateWithNoInnerBufferReportsBadConfig)
{
    ErrorHandlerFake_Install(nullptr);

    overflow = SolidSyslogZephyrSignalBuffer_Create(nullptr, &signal);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrSignalBufferErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_NULL_INNER
    );
}

TEST(SolidSyslogZephyrSignalBufferPool, CreateWithNoInnerBufferTakesNoSlot)
{
    overflow = SolidSyslogZephyrSignalBuffer_Create(nullptr, &signal);
    FillPool();

    CHECK_IS_FALLBACK(overflow, pooled);
    for (auto* handle : pooled)
    {
        CHECK_TRUE(handle != SolidSyslogNullBuffer_Get());
    }
}

TEST(SolidSyslogZephyrSignalBufferPool, CreateWithNoSemaphoreReportsBadConfig)
{
    ErrorHandlerFake_Install(nullptr);

    overflow = SolidSyslogZephyrSignalBuffer_Create(&inner, nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrSignalBufferErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_NULL_SIGNAL
    );
}

TEST(SolidSyslogZephyrSignalBufferPool, CreateWithNoSemaphoreTakesNoSlot)
{
    overflow = SolidSyslogZephyrSignalBuffer_Create(&inner, nullptr);
    FillPool();

    CHECK_IS_FALLBACK(overflow, pooled);
    for (auto* handle : pooled)
    {
        CHECK_TRUE(handle != SolidSyslogNullBuffer_Get());
    }
}

TEST(SolidSyslogZephyrSignalBufferPool, TheErrorSourceNamesEveryDetail)
{
    STRCMP_EQUAL(
        "UNKNOWN_DESTROY",
        SolidSyslogZephyrSignalBufferErrors_Name(SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_UNKNOWN_DESTROY)
    );
    for (int32_t detail = 0; detail < SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_MAX; detail++)
    {
        CHECK_TRUE(SolidSyslogZephyrSignalBufferErrors_Name(detail) != nullptr);
    }
    POINTERS_EQUAL(nullptr, SolidSyslogZephyrSignalBufferErrors_Name(SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_MAX));
    CHECK(SolidSyslogZephyrSignalBufferErrors_Name == SolidSyslogZephyrSignalBufferErrorSource.DetailName);
}
