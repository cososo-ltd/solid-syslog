/* The Zephyr target's clock on a board with a real-time clock - see
 * BddTargetBoardClock.h.
 *
 * The pack's clock callback reads Zephyr's realtime clock, which starts from
 * nothing at every reset. The board's real-time clock, the devicetree alias
 * rtc, keeps the time through a reset, so the realtime clock is set from it
 * as the target starts, and `set time` sets both. */
#include "BddTargetBoardClock.h"

#include "SolidSyslogZephyrClock.h"

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/rtc.h>
#include <zephyr/init.h>
#include <zephyr/sys/clock.h>
#include <zephyr/sys/timeutil.h>

#include <time.h>

static const struct device* const rtc = DEVICE_DT_GET(DT_ALIAS(rtc));

static bool isSet = false;

static int TakeTheTimeFromTheRtc(void);
static inline bool SetRealtime(time_t seconds, long nanoseconds);

SYS_INIT(TakeTheTimeFromTheRtc, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

/* The driver answers with an error until its calendar has been set. */
static int TakeTheTimeFromTheRtc(void)
{
    struct rtc_time now = {0};
    if (rtc_get_time(rtc, &now) == 0)
    {
        isSet = SetRealtime(timeutil_timegm(rtc_time_to_tm(&now)), (long) now.tm_nsec);
    }
    return 0;
}

static inline bool SetRealtime(time_t seconds, long nanoseconds)
{
    const struct timespec now = {.tv_sec = seconds, .tv_nsec = nanoseconds};
    return sys_clock_settime(SYS_CLOCK_REALTIME, &now) == 0;
}

bool BddTargetBoardClock_Set(uint32_t secondsSinceEpoch)
{
    time_t seconds = (time_t) secondsSinceEpoch;
    struct rtc_time calendar = {0};
    (void) gmtime_r(&seconds, rtc_time_to_tm(&calendar));
    bool ok = (rtc_set_time(rtc, &calendar) == 0) && SetRealtime(seconds, 0);
    isSet = isSet || ok;
    return ok;
}

bool BddTargetBoardClock_IsSet(void)
{
    return isSet;
}

void BddTargetBoardClock_GetTimestamp(struct SolidSyslogTimestamp* timestamp)
{
    SolidSyslogZephyr_GetTimestamp(timestamp);
}
