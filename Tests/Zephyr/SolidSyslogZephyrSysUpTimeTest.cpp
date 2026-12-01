#include <stdint.h>

#include "CppUTest/TestHarness.h"

#include "SolidSyslogZephyrSysUpTime.h"
#include "ZephyrKernelFake.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrSysUpTime)
{
    void setup() override
    {
        ZephyrKernelFake_Reset();
    }
};

// clang-format on

TEST(SolidSyslogZephyrSysUpTime, ReturnsZeroAtBoot)
{
    UNSIGNED_LONGS_EQUAL(0U, SolidSyslogZephyr_GetSysUpTime());
}

TEST(SolidSyslogZephyrSysUpTime, ReturnsOneHundredthAfterTenMilliseconds)
{
    ZephyrKernelFake_SetUptimeMilliseconds(10);

    UNSIGNED_LONGS_EQUAL(1U, SolidSyslogZephyr_GetSysUpTime());
}
