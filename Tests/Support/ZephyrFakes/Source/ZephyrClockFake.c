#include "ZephyrClockFake.h"

#include <stdint.h>
#include <time.h>

#include <zephyr/sys/clock.h>

static struct timespec clockFakeOffset;

void ZephyrClockFake_Reset(void)
{
    clockFakeOffset = (struct timespec) {0};
}

void ZephyrClockFake_SetRealtimeOffset(int64_t seconds, int32_t nanoseconds)
{
    clockFakeOffset.tv_sec = (time_t) seconds;
    clockFakeOffset.tv_nsec = nanoseconds;
}

void sys_clock_getrtoffset(struct timespec* tp)
{
    *tp = clockFakeOffset;
}

int sys_clock_gettime(int clock_id, struct timespec* tp)
{
    (void) clock_id;
    *tp = clockFakeOffset;
    return 0;
}
