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
