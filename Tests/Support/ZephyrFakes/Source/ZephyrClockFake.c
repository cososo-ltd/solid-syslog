#include "ZephyrClockFake.h"

#include <stdint.h>
#include <time.h>

#include <zephyr/sys/clock.h>

static struct timespec clockFakeOffset;
static int64_t clockFakeUptimeSeconds;
static int clockFakeGetTimeResult;

void ZephyrClockFake_Reset(void)
{
    clockFakeOffset = (struct timespec) {0};
    clockFakeUptimeSeconds = 0;
    clockFakeGetTimeResult = 0;
}

void ZephyrClockFake_SetRealtimeOffset(int64_t seconds, int32_t nanoseconds)
{
    clockFakeOffset.tv_sec = (time_t) seconds;
    clockFakeOffset.tv_nsec = nanoseconds;
}

void ZephyrClockFake_SetUptimeSeconds(int64_t seconds)
{
    clockFakeUptimeSeconds = seconds;
}

void ZephyrClockFake_SetGetTimeResult(int result)
{
    clockFakeGetTimeResult = result;
}

void sys_clock_getrtoffset(struct timespec* tp)
{
    *tp = clockFakeOffset;
}

int sys_clock_gettime(int clock_id, struct timespec* tp)
{
    (void) clock_id;
    if (clockFakeGetTimeResult == 0)
    {
        tp->tv_sec = clockFakeOffset.tv_sec + (time_t) clockFakeUptimeSeconds;
        tp->tv_nsec = clockFakeOffset.tv_nsec;
    }
    return clockFakeGetTimeResult;
}
