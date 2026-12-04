#ifndef ZEPHYRCLOCKFAKE_H
#define ZEPHYRCLOCKFAKE_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Zephyr's realtime clock is its uptime plus an offset, which is zero
     * until something sets the clock. The fake keeps the same two parts. */
    void ZephyrClockFake_Reset(void);

    void ZephyrClockFake_SetRealtimeOffset(int64_t seconds, int32_t nanoseconds);
    void ZephyrClockFake_SetUptimeSeconds(int64_t seconds);

    /* Makes sys_clock_gettime answer this and write nothing. */
    void ZephyrClockFake_SetGetTimeResult(int result);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRCLOCKFAKE_H */
