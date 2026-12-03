#include "CppUTest/TestHarness.h"

#include "SolidSyslogTimestamp.h"
#include "SolidSyslogZephyrClock.h"
#include "ZephyrClockFake.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrClock)
{
    void setup() override
    {
        ZephyrClockFake_Reset();
    }

    static struct SolidSyslogTimestamp getTimestamp()
    {
        struct SolidSyslogTimestamp timestamp = {2026, 1, 2, 3, 4, 5, 6, 7};
        SolidSyslogZephyr_GetTimestamp(&timestamp);
        return timestamp;
    }
};

// clang-format on

TEST(SolidSyslogZephyrClock, AClockNothingHasSetGivesNoTimestamp)
{
    struct SolidSyslogTimestamp none = {};
    struct SolidSyslogTimestamp timestamp = getTimestamp();

    MEMCMP_EQUAL(&none, &timestamp, sizeof(none));
}
