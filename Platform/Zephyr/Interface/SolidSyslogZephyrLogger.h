/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The logger the pack wires for a Zephyr application from Kconfig, for code
 *  that logs. The application creates nothing: it turns the logger on in
 *  Kconfig, and logs through the handles this header gives it. What the
 *  logger asks of the application in return is in
 *  SolidSyslogZephyrLoggerApplication.h, which code that only logs does not
 *  need. */
#ifndef SOLIDSYSLOGZEPHYRLOGGER_H
#define SOLIDSYSLOGZEPHYRLOGGER_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslog;
    struct SolidSyslogChannel;

    /** The logger, for SolidSyslog_Log. It is created at the application
     *  level of Zephyr's start-up, so it is there from main onwards. */
    struct SolidSyslog* SolidSyslogZephyrLogger_Get(void);

    /** Destroy the logger and release everything it drew, for an application
     *  that shuts logging down. No thread may be logging. With the service
     *  thread built, this ends that thread first and waits for it, which can
     *  take as long as the pass it is in; the thread is not started again.
     *  Not to be called from the service thread or from an ISR. */
    void SolidSyslogZephyrLogger_Destroy(void);

    /** The channel onto the logger, for SolidSyslogChannel_Log from a thread
     *  in user mode, which cannot reach the logger itself. It carries the
     *  APP-NAME Kconfig names. The handle is in
     *  SolidSyslogZephyrChannelPartition, which each memory domain whose
     *  threads log must hold. Defined only in a build whose Kconfig turns
     *  the logger's channel on, so a build without it that calls this does
     *  not link. */
    struct SolidSyslogChannel* SolidSyslogZephyrLogger_GetChannel(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRLOGGER_H */
