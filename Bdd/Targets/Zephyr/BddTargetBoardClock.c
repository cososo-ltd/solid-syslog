/* The Zephyr target's clock - see BddTargetBoardClock.h.
 *
 * The time is Zephyr's realtime clock, which the harness sets and the pack's
 * clock callback reads. */
#include "BddTargetBoardClock.h"

#include "SolidSyslogZephyrClock.h"

#include <zephyr/sys/clock.h>

#include <time.h>

static bool isSet = false;

bool BddTargetBoardClock_Set(uint32_t secondsSinceEpoch)
{
    const struct timespec now = {.tv_sec = (time_t) secondsSinceEpoch, .tv_nsec = 0};
    isSet = (sys_clock_settime(SYS_CLOCK_REALTIME, &now) == 0);
    return isSet;
}

bool BddTargetBoardClock_IsSet(void)
{
    return isSet;
}

void BddTargetBoardClock_GetTimestamp(struct SolidSyslogTimestamp* timestamp)
{
    SolidSyslogZephyr_GetTimestamp(timestamp);
}
