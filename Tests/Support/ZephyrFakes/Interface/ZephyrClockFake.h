#ifndef ZEPHYRCLOCKFAKE_H
#define ZEPHYRCLOCKFAKE_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Zephyr's realtime clock is its uptime plus an offset, which is zero
     * until something sets the clock. The fake keeps the same two parts. */
    void ZephyrClockFake_Reset(void);

    void ZephyrClockFake_SetRealtimeOffset(int64_t seconds, int32_t nanoseconds);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRCLOCKFAKE_H */
