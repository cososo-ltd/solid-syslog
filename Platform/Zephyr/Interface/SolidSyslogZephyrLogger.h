/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The logger the pack wires for a Zephyr application from Kconfig. The
 *  application creates nothing: it turns the logger on in Kconfig, and logs
 *  through the handle this header gives it. The functions that change the
 *  logger are for after it has been created; creation starts it as Kconfig
 *  says. */
#ifndef SOLIDSYSLOGZEPHYRLOGGER_H
#define SOLIDSYSLOGZEPHYRLOGGER_H

#include <stdbool.h>

#include "SolidSyslogCaptureState.h"
#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslog;
    struct SolidSyslogChannel;
    struct SolidSyslogTimeQuality;

    /** The transports Kconfig can build into the logger. */
    enum SolidSyslogZephyrLoggerTransport
    {
        SOLIDSYSLOG_ZEPHYR_LOGGER_UDP,
        SOLIDSYSLOG_ZEPHYR_LOGGER_TCP,
        SOLIDSYSLOG_ZEPHYR_LOGGER_TLS,
        SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX /**< One past the last transport; never selected. */
    };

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

    /** Name the collector: a name or a numeric address. The logger starts
     *  with none, and holds its records until it is given one, so call this
     *  once the device can send - the network is up and whatever the
     *  transport needs is in place. The host is copied, up to
     *  SOLIDSYSLOG_MAX_HOST_SIZE - 1 bytes, and the sender resolves it before
     *  the next record it sends. An empty host holds the records again. */
    void SolidSyslogZephyrLogger_SetHost(const char* host);

    /** Choose the transport the next record leaves by, among those Kconfig
     *  built. The logger starts on the one Kconfig names. Leaving a
     *  transport closes its connection. */
    void SolidSyslogZephyrLogger_SelectTransport(enum SolidSyslogZephyrLoggerTransport transport);

    /** Say whether the device captures. The logger starts as Kconfig says,
     *  on or undecided, and asks at each log and each service pass, so the
     *  answer may change while the device runs. SolidSyslogConfig's
     *  GetCaptureState says what each state does to a record. */
    void SolidSyslogZephyrLogger_SetCaptureState(enum SolidSyslogCaptureState state);

    /** Say whether the store may be used. The logger starts as Kconfig
     *  says, ready or not, and asks at each service pass. While the store is
     *  not ready a record waits in the buffer, and what the store is kept in
     *  is not read or written. SolidSyslogConfig's IsStoreReady has the
     *  detail. Defined only in a build whose Kconfig gives the logger a store. */
    void SolidSyslogZephyrLogger_SetStoreReady(bool isReady);

    /** Yours to define, in a build whose Kconfig turns the timeQuality
     *  element on; a build that does not define it does not link. The logger
     *  calls it for each record, on the thread that logs, to ask how far the
     *  clock is to be trusted. SolidSyslogTimeQuality.h has the fields. */
    void SolidSyslogZephyrLogger_GetTimeQuality(struct SolidSyslogTimeQuality * timeQuality);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRLOGGER_H */
