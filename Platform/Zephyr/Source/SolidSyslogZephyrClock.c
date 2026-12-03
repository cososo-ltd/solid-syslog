/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrClock.h"

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include <zephyr/sys/clock.h>

#include "SolidSyslogTimestamp.h"

enum
{
    ZEPHYR_CLOCK_TM_YEAR_BASE = 1900,
    ZEPHYR_CLOCK_NANOSECONDS_PER_MICROSECOND = 1000
};

static inline bool ZephyrClock_HasBeenSet(void);
static inline bool ZephyrClock_GetBrokenDownTime(struct timespec* now, struct tm* breakdown);
static inline void ZephyrClock_PopulateTimestamp(
    struct SolidSyslogTimestamp* timestamp,
    const struct timespec* now,
    const struct tm* breakdown
);

void SolidSyslogZephyr_GetTimestamp(struct SolidSyslogTimestamp* timestamp)
{
    struct timespec now;
    struct tm breakdown;

    *timestamp = (struct SolidSyslogTimestamp) {0};

    if (ZephyrClock_HasBeenSet() && ZephyrClock_GetBrokenDownTime(&now, &breakdown))
    {
        ZephyrClock_PopulateTimestamp(timestamp, &now, &breakdown);
    }
}

/* Zephyr's realtime clock is its uptime plus an offset that is zero until
 * something sets the clock. */
static inline bool ZephyrClock_HasBeenSet(void)
{
    struct timespec offset;
    sys_clock_getrtoffset(&offset);
    return (offset.tv_sec != 0) || (offset.tv_nsec != 0);
}

static inline bool ZephyrClock_GetBrokenDownTime(struct timespec* now, struct tm* breakdown)
{
    bool ok = (sys_clock_gettime(SYS_CLOCK_REALTIME, now) == 0);
    if (ok)
    {
        (void) gmtime_r(&now->tv_sec, breakdown);
    }
    return ok;
}

static inline void ZephyrClock_PopulateTimestamp(
    struct SolidSyslogTimestamp* timestamp,
    const struct timespec* now,
    const struct tm* breakdown
)
{
    timestamp->Year = (uint16_t) (breakdown->tm_year + ZEPHYR_CLOCK_TM_YEAR_BASE);
    timestamp->Month = (uint8_t) (breakdown->tm_mon + 1);
    timestamp->Day = (uint8_t) breakdown->tm_mday;
    timestamp->Hour = (uint8_t) breakdown->tm_hour;
    timestamp->Minute = (uint8_t) breakdown->tm_min;
    timestamp->Second = (uint8_t) breakdown->tm_sec;
    timestamp->Microsecond = (uint32_t) (now->tv_nsec / ZEPHYR_CLOCK_NANOSECONDS_PER_MICROSECOND);
}
