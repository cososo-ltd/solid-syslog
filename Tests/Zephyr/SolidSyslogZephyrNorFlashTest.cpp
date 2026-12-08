#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "SolidSyslogNorFlash.h"
#include "SolidSyslogNullNorFlash.h"
#include "SolidSyslogZephyrNorFlash.h"
#include "ZephyrFlashFake.h"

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

    LONGS_EQUAL(ZEPHYR_FLASH_FAKE_PARTITION_BYTES / ZEPHYR_FLASH_FAKE_PAGE_BYTES, SolidSyslogNorFlash_GetBlockCount(flash));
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
