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

// A guard on which kernel call is read. k_uptime_get_32 is the same count
// truncated to 32 bits, and an adapter over it would answer zero here.
TEST(SolidSyslogZephyrSysUpTime, KeepsCountingPastThirtyTwoBitsOfMilliseconds)
{
    ZephyrKernelFake_SetUptimeMilliseconds(INT64_C(4294967296));

    UNSIGNED_LONGS_EQUAL(429496729U, SolidSyslogZephyr_GetSysUpTime());
}

TEST(SolidSyslogZephyrSysUpTime, DropsAPartHundredth)
{
    ZephyrKernelFake_SetUptimeMilliseconds(19);

    UNSIGNED_LONGS_EQUAL(1U, SolidSyslogZephyr_GetSysUpTime());
}

TEST(SolidSyslogZephyrSysUpTime, WrapsWhereTheFieldDoes)
{
    ZephyrKernelFake_SetUptimeMilliseconds(INT64_C(42949672960));

    UNSIGNED_LONGS_EQUAL(0U, SolidSyslogZephyr_GetSysUpTime());
}
