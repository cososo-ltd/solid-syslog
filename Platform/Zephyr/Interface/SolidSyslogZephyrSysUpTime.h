/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The Zephyr SolidSyslogSysUpTimeFunction, for the MetaSd structured-data
 *  element. */
#ifndef SOLIDSYSLOGZEPHYRSYSUPTIME_H
#define SOLIDSYSLOGZEPHYRSYSUPTIME_H

#include "SolidSyslogExternC.h"
#include <stdint.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Hundredths of a second of uptime from k_uptime_get, for the meta-SD
     *  sysUpTime field. */
    uint32_t SolidSyslogZephyr_GetSysUpTime(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRSYSUPTIME_H */
