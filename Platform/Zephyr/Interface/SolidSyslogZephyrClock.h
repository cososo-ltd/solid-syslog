/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The Zephyr SolidSyslogClockFunction, for SolidSyslogConfig.Clock. */
#ifndef SOLIDSYSLOGZEPHYRCLOCK_H
#define SOLIDSYSLOGZEPHYRCLOCK_H

#include "SolidSyslogExternC.h"

struct SolidSyslogTimestamp;

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Fills @p timestamp in UTC from Zephyr's realtime clock
     *  (SYS_CLOCK_REALTIME), or zeroes it while nothing has set that clock.
     *  Zephyr counts the clock from the epoch at boot, and it is set once
     *  sys_clock_settime has given it an offset from uptime, whoever calls
     *  it. */
    void SolidSyslogZephyr_GetTimestamp(struct SolidSyslogTimestamp * timestamp);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRCLOCK_H */
