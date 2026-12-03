#include <cerrno>
#include <cstdint>

#include "CppUTest/TestHarness.h"

#include "SolidSyslogTimestamp.h"
#include "SolidSyslogZephyrClock.h"
#include "ZephyrClockFake.h"

// clang-format off
#define CHECK_NO_TIMESTAMP() \
    { \
        struct SolidSyslogTimestamp none = {}; \
        struct SolidSyslogTimestamp timestamp = getTimestamp(); \
        MEMCMP_EQUAL(&none, &timestamp, sizeof(none)); \
    }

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
    CHECK_NO_TIMESTAMP();
}

// 2025-04-02T03:04:05Z
TEST(SolidSyslogZephyrClock, AClockThatHasBeenSetGivesItsDateAndTimeInUtc)
{
    ZephyrClockFake_SetRealtimeOffset(INT64_C(1743563045), 0);

    struct SolidSyslogTimestamp timestamp = getTimestamp();

    LONGS_EQUAL(2025, timestamp.Year);
    LONGS_EQUAL(4, timestamp.Month);
    LONGS_EQUAL(2, timestamp.Day);
    LONGS_EQUAL(3, timestamp.Hour);
    LONGS_EQUAL(4, timestamp.Minute);
    LONGS_EQUAL(5, timestamp.Second);
    LONGS_EQUAL(0, timestamp.Microsecond);
    LONGS_EQUAL(0, timestamp.UtcOffsetMinutes);
}

TEST(SolidSyslogZephyrClock, GivesTheMicrosecondsOfTheSecond)
{
    ZephyrClockFake_SetRealtimeOffset(INT64_C(1743563045), 123456789);

    LONGS_EQUAL(123456, getTimestamp().Microsecond);
}

// The offset Zephyr holds is zero only while nothing has set the clock, so a
// part of a second is an offset too.
TEST(SolidSyslogZephyrClock, AClockSetToWithinASecondOfUptimeHasBeenSet)
{
    ZephyrClockFake_SetRealtimeOffset(0, 500000000);

    LONGS_EQUAL(1970, getTimestamp().Year);
}

// A guard on which call is read: the offset alone is the time at boot.
TEST(SolidSyslogZephyrClock, TheTimeMovesOnWithUptime)
{
    ZephyrClockFake_SetRealtimeOffset(INT64_C(1743563045), 0);
    ZephyrClockFake_SetUptimeSeconds(60);

    LONGS_EQUAL(5, getTimestamp().Minute);
}

TEST(SolidSyslogZephyrClock, AClockThatCannotBeReadGivesNoTimestamp)
{
    ZephyrClockFake_SetRealtimeOffset(INT64_C(1743563045), 0);
    ZephyrClockFake_SetGetTimeResult(-EINVAL);

    CHECK_NO_TIMESTAMP();
}

// Zephyr saturates the clock at the top of its range, where there is no year
// to give.
TEST(SolidSyslogZephyrClock, ATimeBeyondTheCalendarGivesNoTimestamp)
{
    ZephyrClockFake_SetRealtimeOffset(INT64_MAX, 0);

    CHECK_NO_TIMESTAMP();
}
