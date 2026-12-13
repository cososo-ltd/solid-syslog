/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The logger the pack wires for a Zephyr application from Kconfig. The
 *  application creates nothing: it turns the logger on in Kconfig, and logs
 *  through the handle this header gives it. */
#ifndef SOLIDSYSLOGZEPHYRLOGGER_H
#define SOLIDSYSLOGZEPHYRLOGGER_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslog;
    struct SolidSyslogTimeQuality;

    /** The logger, for SolidSyslog_Log. It is created at the application
     *  level of Zephyr's start-up, so it is there from main onwards. */
    struct SolidSyslog* SolidSyslogZephyrLogger_Get(void);

    /** Yours to define, in a build whose Kconfig turns the timeQuality
     *  element on; a build that does not define it does not link. The logger
     *  calls it for each record, on the thread that logs, to ask how far the
     *  clock is to be trusted. SolidSyslogTimeQuality.h has the fields. */
    void SolidSyslogZephyrLogger_GetTimeQuality(struct SolidSyslogTimeQuality * timeQuality);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRLOGGER_H */
