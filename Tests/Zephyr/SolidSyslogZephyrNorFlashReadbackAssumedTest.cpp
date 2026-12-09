#include "CppUTest/TestHarness.h"

#include "SolidSyslogNorFlash.h"
#include "SolidSyslogNullNorFlash.h"
#include "SolidSyslogZephyrNorFlash.h"
#include "ZephyrFlashFake.h"

// The adapter over the body a Zephyr older than 4.5 is given, whose drivers
// cannot say whether an erased byte reads back.

// clang-format off
TEST_GROUP(SolidSyslogZephyrNorFlashReadbackAssumed)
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

TEST(SolidSyslogZephyrNorFlashReadbackAssumed, TakesADeviceWithoutAskingWhetherItsErasedBytesReadBack)
{
    ZephyrFlashFake_SetErasedValueReadable(false);

    flash = SolidSyslogZephyrNorFlash_Create(&config);

    CHECK_TRUE(flash != SolidSyslogNullNorFlash_Get());
}
