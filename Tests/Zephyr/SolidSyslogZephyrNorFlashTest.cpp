#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <array>
#include <cerrno>
#include <cstdint>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNorFlash.h"
#include "SolidSyslogNorFlashCategories.h"
#include "SolidSyslogNullNorFlash.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrNorFlash.h"
#include "SolidSyslogZephyrNorFlashErrors.h"
#include "ZephyrFlashFake.h"

// Asserts the call raised exactly the fault naming this operation, with the
// negative errno Zephyr answered behind it.
#define CHECK_IO_FAILURE_REPORTED(code, zephyrError) \
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(      \
        SOLIDSYSLOG_SEVERITY_ERROR,                  \
        &SolidSyslogZephyrNorFlashErrorSource,       \
        SOLIDSYSLOG_CAT_NOR_FLASH_IO_FAILED,         \
        code,                                        \
        zephyrError                                  \
    )

// Asserts Create refused, answering the Null flash, for exactly this reason.
#define CHECK_REFUSED_AS_BAD_CONFIG(code)                     \
    {                                                         \
        POINTERS_EQUAL(SolidSyslogNullNorFlash_Get(), flash); \
        CHECK_ERROR_REPORTED_ONCE(                            \
            SOLIDSYSLOG_SEVERITY_CRITICAL,                    \
            &SolidSyslogZephyrNorFlashErrorSource,            \
            SOLIDSYSLOG_CAT_BAD_CONFIG,                       \
            code                                              \
        );                                                    \
    }

// clang-format off
TEST_GROUP(SolidSyslogZephyrNorFlash)
{
    struct SolidSyslogZephyrNorFlashConfig config = {};
    struct SolidSyslogNorFlash* flash = nullptr;

    void setup() override
    {
        ZephyrFlashFake_Reset();
        config.PartitionId = ZEPHYR_FLASH_FAKE_PARTITION_ID;
    }

    void teardown() override
    {
        if ((flash != nullptr) && (flash != SolidSyslogNullNorFlash_Get()))
        {
            SolidSyslogZephyrNorFlash_Destroy(flash);
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrNorFlash, CreatesAFlashOverThePartition)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_TRUE(flash != SolidSyslogNullNorFlash_Get());
    CALLED_FAKE(ZephyrFlashFake_Open, ONCE);
}

TEST(SolidSyslogZephyrNorFlash, HasBlocksOfThePartitionsPageSize)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);

    LONGS_EQUAL(ZEPHYR_FLASH_FAKE_PAGE_BYTES, SolidSyslogNorFlash_GetBlockSize(flash));
}

TEST(SolidSyslogZephyrNorFlash, HasABlockForEachPageOfThePartition)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);

    LONGS_EQUAL(
        ZEPHYR_FLASH_FAKE_PARTITION_BYTES / ZEPHYR_FLASH_FAKE_PAGE_BYTES,
        SolidSyslogNorFlash_GetBlockCount(flash)
    );
}

TEST(SolidSyslogZephyrNorFlash, ReadsTheBytesAtAnOffsetInABlock)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);
    const size_t secondBlock = ZEPHYR_FLASH_FAKE_PARTITION_OFFSET + ZEPHYR_FLASH_FAKE_PAGE_BYTES;
    ZephyrFlashFake_DeviceBytes()[secondBlock + 5U] = 0xA5U;
    ZephyrFlashFake_DeviceBytes()[secondBlock + 6U] = 0x5AU;
    uint8_t bytes[2] = {};

    CHECK_TRUE(SolidSyslogNorFlash_Read(flash, 1U, 5U, bytes, sizeof(bytes)));

    BYTES_EQUAL(0xA5U, bytes[0]);
    BYTES_EQUAL(0x5AU, bytes[1]);
}

TEST(SolidSyslogZephyrNorFlash, ProgramsTheBytesAtAnOffsetInABlock)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);
    const size_t thirdBlock = ZEPHYR_FLASH_FAKE_PARTITION_OFFSET + (2U * ZEPHYR_FLASH_FAKE_PAGE_BYTES);
    const uint8_t bytes[2] = {0x12U, 0x34U};

    CHECK_TRUE(SolidSyslogNorFlash_Program(flash, 2U, 7U, bytes, sizeof(bytes)));

    BYTES_EQUAL(0x12U, ZephyrFlashFake_DeviceBytes()[thirdBlock + 7U]);
    BYTES_EQUAL(0x34U, ZephyrFlashFake_DeviceBytes()[thirdBlock + 8U]);
}

TEST(SolidSyslogZephyrNorFlash, ErasesOneBlock)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);
    const size_t fourthBlock = ZEPHYR_FLASH_FAKE_PARTITION_OFFSET + (3U * ZEPHYR_FLASH_FAKE_PAGE_BYTES);
    ZephyrFlashFake_DeviceBytes()[fourthBlock] = 0x00U;

    CHECK_TRUE(SolidSyslogNorFlash_Erase(flash, 3U));

    BYTES_EQUAL(0xFFU, ZephyrFlashFake_DeviceBytes()[fourthBlock]);
    LONGS_EQUAL(3U * ZEPHYR_FLASH_FAKE_PAGE_BYTES, ZephyrFlashFake_LastEraseOffset());
    LONGS_EQUAL(ZEPHYR_FLASH_FAKE_PAGE_BYTES, ZephyrFlashFake_LastEraseSize());
}

TEST(SolidSyslogZephyrNorFlash, FailsAndReportsAReadZephyrFails)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);
    ZephyrFlashFake_SetReadResult(-EIO);
    ErrorHandlerFake_Install(nullptr);
    uint8_t byte = 0U;

    CHECK_FALSE(SolidSyslogNorFlash_Read(flash, 0U, 0U, &byte, sizeof(byte)));

    CHECK_IO_FAILURE_REPORTED(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_READ_FAILED, -EIO);
}

TEST(SolidSyslogZephyrNorFlash, FailsAndReportsAProgramZephyrFails)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);
    ZephyrFlashFake_SetWriteResult(-EIO);
    ErrorHandlerFake_Install(nullptr);
    const uint8_t byte = 0U;

    CHECK_FALSE(SolidSyslogNorFlash_Program(flash, 0U, 0U, &byte, sizeof(byte)));

    CHECK_IO_FAILURE_REPORTED(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PROGRAM_FAILED, -EIO);
}

TEST(SolidSyslogZephyrNorFlash, FailsAndReportsAnEraseZephyrFails)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);
    ZephyrFlashFake_SetEraseResult(-EIO);
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(SolidSyslogNorFlash_Erase(flash, 0U));

    CHECK_IO_FAILURE_REPORTED(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASE_FAILED, -EIO);
}

TEST(SolidSyslogZephyrNorFlash, RefusesANullConfig)
{
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(nullptr);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_NULL_CONFIG);
    CALLED_FAKE(ZephyrFlashFake_Open, NEVER);
}

TEST(SolidSyslogZephyrNorFlash, RefusesAPartitionZephyrDoesNotOpen)
{
    config.PartitionId = ZEPHYR_FLASH_FAKE_PARTITION_ID + 1;
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    POINTERS_EQUAL(SolidSyslogNullNorFlash_Get(), flash);
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrNorFlashErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_OPENED,
        -ENOENT
    );
}

TEST(SolidSyslogZephyrNorFlash, DoesNotStartOverADeviceThatIsNotReady)
{
    ZephyrFlashFake_SetDeviceReady(false);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    POINTERS_EQUAL(SolidSyslogNullNorFlash_Get(), flash);
    CHECK_IO_FAILURE_REPORTED(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_DEVICE_NOT_READY, -ENODEV);
}

TEST(SolidSyslogZephyrNorFlash, RefusesADeviceThatDoesNotEraseToAllOnes)
{
    ZephyrFlashFake_SetErasedValue(0x00U);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASED_VALUE_NOT_ALL_ONES);
}

TEST(SolidSyslogZephyrNorFlash, RefusesADeviceWhoseErasedBytesDoNotReadBackAsErased)
{
    ZephyrFlashFake_SetErasedValueReadable(false);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASED_VALUE_NOT_ALL_ONES);
}

TEST(SolidSyslogZephyrNorFlash, RefusesADeviceThatWritesMoreThanAByteAtATime)
{
    ZephyrFlashFake_SetWriteBlockSize(4U);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_WRITE_BLOCK_NOT_ONE_BYTE);
}

TEST(SolidSyslogZephyrNorFlash, RefusesADeviceThatHasNoEraseOfItsOwn)
{
    ZephyrFlashFake_SetExplicitErase(false);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_NO_EXPLICIT_ERASE);
}

TEST(SolidSyslogZephyrNorFlash, RefusesAPartitionThatStartsWithinAPage)
{
    ZephyrFlashFake_SetPartition(ZEPHYR_FLASH_FAKE_PARTITION_OFFSET + 100U, ZEPHYR_FLASH_FAKE_PARTITION_BYTES - 100U);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_WHOLE_PAGES);
}

TEST(SolidSyslogZephyrNorFlash, RefusesAPartitionThatEndsWithinAPage)
{
    ZephyrFlashFake_SetPartition(ZEPHYR_FLASH_FAKE_PARTITION_OFFSET, ZEPHYR_FLASH_FAKE_PARTITION_BYTES - 100U);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_WHOLE_PAGES);
}

TEST(SolidSyslogZephyrNorFlash, RefusesAPartitionOfWholePagesWorthThatStartsWithinAPage)
{
    ZephyrFlashFake_SetPartition(ZEPHYR_FLASH_FAKE_PARTITION_OFFSET + 100U, ZEPHYR_FLASH_FAKE_PARTITION_BYTES);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_WHOLE_PAGES);
}

TEST(SolidSyslogZephyrNorFlash, RefusesAPartitionThatReachesPastTheEndOfTheDevice)
{
    ZephyrFlashFake_SetPartition(ZEPHYR_FLASH_FAKE_PARTITION_OFFSET, ZEPHYR_FLASH_FAKE_DEVICE_BYTES);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_WHOLE_PAGES);
}

TEST(SolidSyslogZephyrNorFlash, RefusesAPartitionThatReachesOnePagePastTheEndOfTheDevice)
{
    ZephyrFlashFake_SetPartition(
        ZEPHYR_FLASH_FAKE_PARTITION_OFFSET,
        (ZEPHYR_FLASH_FAKE_DEVICE_BYTES - ZEPHYR_FLASH_FAKE_PARTITION_OFFSET) + ZEPHYR_FLASH_FAKE_PAGE_BYTES
    );
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_WHOLE_PAGES);
}

TEST(SolidSyslogZephyrNorFlash, TakesAPartitionThatIsTheWholeDevice)
{
    ZephyrFlashFake_SetPartition(0U, ZEPHYR_FLASH_FAKE_DEVICE_BYTES);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    LONGS_EQUAL(
        ZEPHYR_FLASH_FAKE_DEVICE_BYTES / ZEPHYR_FLASH_FAKE_PAGE_BYTES,
        SolidSyslogNorFlash_GetBlockCount(flash)
    );
}

TEST(SolidSyslogZephyrNorFlash, RefusesAPartitionWhosePagesDiffer)
{
    ZephyrFlashFake_SetPageSizeFrom(8U, static_cast<size_t>(2U) * ZEPHYR_FLASH_FAKE_PAGE_BYTES);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PAGES_DIFFER);
}

TEST(SolidSyslogZephyrNorFlash, RefusesAPartitionWhoseLaterPagesAreSmaller)
{
    ZephyrFlashFake_SetPageSizeFrom(8U, ZEPHYR_FLASH_FAKE_PAGE_BYTES / 2U);
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PAGES_DIFFER);
}

TEST(SolidSyslogZephyrNorFlash, RefusesPagesThatDifferThoughTheyComeToAsMuchAsPagesAlike)
{
    const size_t firstPage = ZEPHYR_FLASH_FAKE_PARTITION_OFFSET / ZEPHYR_FLASH_FAKE_PAGE_BYTES;
    ZephyrFlashFake_SetPageSize(firstPage, ZEPHYR_FLASH_FAKE_PAGE_BYTES / 2U);
    ZephyrFlashFake_SetPageSize(firstPage + 1U, ZEPHYR_FLASH_FAKE_PAGE_BYTES + (ZEPHYR_FLASH_FAKE_PAGE_BYTES / 2U));
    ErrorHandlerFake_Install(nullptr);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_REFUSED_AS_BAD_CONFIG(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PAGES_DIFFER);
}

TEST(SolidSyslogZephyrNorFlash, ClosesThePartitionWhenDestroyed)
{
    flash = SolidSyslogZephyrNorFlash_Create(&config);

    SolidSyslogZephyrNorFlash_Destroy(flash);
    flash = nullptr;

    CALLED_FAKE(ZephyrFlashFake_Close, ONCE);
}

TEST(SolidSyslogZephyrNorFlash, ClosesNoPartitionWhenZephyrDidNotOpenOne)
{
    config.PartitionId = ZEPHYR_FLASH_FAKE_PARTITION_ID + 1;

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CALLED_FAKE(ZephyrFlashFake_Close, NEVER);
}

TEST(SolidSyslogZephyrNorFlash, IsTheNullFlashOnceDestroyed)
{
    struct SolidSyslogNorFlash* destroyed = SolidSyslogZephyrNorFlash_Create(&config);

    SolidSyslogZephyrNorFlash_Destroy(destroyed);

    LONGS_EQUAL(0, SolidSyslogNorFlash_GetBlockSize(destroyed));
    LONGS_EQUAL(0, SolidSyslogNorFlash_GetBlockCount(destroyed));
}

TEST(SolidSyslogZephyrNorFlash, ReportsADestroyOfSomethingItDidNotCreate)
{
    struct SolidSyslogNorFlashDummy
    {
        void* members[5];
    } notAFlash = {};

    ErrorHandlerFake_Install(nullptr);

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast) -- a handle the pool never issued
    SolidSyslogZephyrNorFlash_Destroy(reinterpret_cast<struct SolidSyslogNorFlash*>(&notAFlash));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrNorFlashErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrNorFlash, ReportsASecondDestroyOfTheSameFlash)
{
    struct SolidSyslogNorFlash* destroyed = SolidSyslogZephyrNorFlash_Create(&config);
    SolidSyslogZephyrNorFlash_Destroy(destroyed);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrNorFlash_Destroy(destroyed);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrNorFlashErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrNorFlash, NamesEveryDetailItReports)
{
    STRCMP_EQUAL("PAGES_DIFFER", SolidSyslogZephyrNorFlashErrors_Name(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PAGES_DIFFER));
    for (int32_t detail = 0; detail < SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_MAX; detail++)
    {
        CHECK_TRUE(SolidSyslogZephyrNorFlashErrors_Name(detail) != nullptr);
    }
    POINTERS_EQUAL(nullptr, SolidSyslogZephyrNorFlashErrors_Name(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_MAX));
}

TEST(SolidSyslogZephyrNorFlash, NamesItselfAsTheSourceOfWhatItReports)
{
    STRCMP_EQUAL("ZephyrNorFlash", SolidSyslogZephyrNorFlashErrorSource.Name);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrNorFlashPool)
{
    struct SolidSyslogZephyrNorFlashConfig config = {};
    std::array<struct SolidSyslogNorFlash*, SOLIDSYSLOG_NOR_FLASH_POOL_SIZE> pooled = {};
    struct SolidSyslogNorFlash* overflow = nullptr;

    void setup() override
    {
        ZephyrFlashFake_Reset();
        config.PartitionId = ZEPHYR_FLASH_FAKE_PARTITION_ID;
    }

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrNorFlash_Destroy(handle);
            }
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogZephyrNorFlash_Create(&config);
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrNorFlashPool, FillsWithoutAReport)
{
    ErrorHandlerFake_Install(nullptr);

    FillPool();

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogZephyrNorFlashPool, ReportsExhaustionAndAnswersTheNullFlash)
{
    FillPool();
    ErrorHandlerFake_Install(nullptr);

    overflow = SolidSyslogZephyrNorFlash_Create(&config);

    POINTERS_EQUAL(SolidSyslogNullNorFlash_Get(), overflow);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrNorFlashErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrNorFlashPool, OpensNoPartitionWhenThePoolIsExhausted)
{
    FillPool();
    const unsigned opens = ZephyrFlashFake_OpenCallCount();

    overflow = SolidSyslogZephyrNorFlash_Create(&config);

    LONGS_EQUAL(opens, ZephyrFlashFake_OpenCallCount());
}

TEST(SolidSyslogZephyrNorFlashPool, GivesBackTheSlotOfAPartitionItRefuses)
{
    ZephyrFlashFake_SetErasedValue(0x00U);
    overflow = SolidSyslogZephyrNorFlash_Create(&config);
    POINTERS_EQUAL(SolidSyslogNullNorFlash_Get(), overflow);
    ZephyrFlashFake_SetErasedValue(0xFFU);

    FillPool();

    /* Every slot: one the refusal kept would leave the last without. */
    for (const auto* handle : pooled)
    {
        CHECK_TRUE(handle != SolidSyslogNullNorFlash_Get());
    }
}

TEST(SolidSyslogZephyrNorFlashPool, HasASlotAgainOnceAFlashIsDestroyed)
{
    FillPool();
    SolidSyslogZephyrNorFlash_Destroy(pooled[0]);

    pooled[0] = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_TRUE(pooled[0] != SolidSyslogNullNorFlash_Get());
}

TEST(SolidSyslogZephyrNorFlashPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrNorFlash_Create(&config);

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}
