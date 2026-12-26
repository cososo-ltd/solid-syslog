/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The logger the pack wires for a Zephyr application from Kconfig. The
 *  application creates nothing: it turns the logger on in Kconfig, and logs
 *  through the handle this header gives it. What is settled when the
 *  application is built is in Kconfig. What is known only once the device
 *  runs the logger asks for, by calling functions the application defines
 *  under the names this header gives, so the application holds each answer
 *  and the logger holds no copy to be kept in step. An answer that changes
 *  needs no call to say so: the logger asks again before it next sends, and
 *  its service thread looks each second while a record waits. */
#ifndef SOLIDSYSLOGZEPHYRLOGGER_H
#define SOLIDSYSLOGZEPHYRLOGGER_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogCaptureState.h"
#include "SolidSyslogEndpoint.h"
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

    /** Where the logger sends, and how. The logger hands it over holding the
     *  transport Kconfig names and nothing else, so an application writes
     *  only what it decides, and what it leaves is Kconfig's. */
    struct SolidSyslogZephyrLoggerCollector
    {
        /** One of the transports Kconfig built. One it did not build is
         *  reported, and the transport Kconfig names is used, at the port
         *  Kconfig names for it. */
        enum SolidSyslogZephyrLoggerTransport Transport;
        /** The collector, as a name or a numeric address, with its
         *  terminator. Empty says the device cannot send yet, and its
         *  records wait. */
        char Host[SOLIDSYSLOG_MAX_HOST_SIZE];
        /** 0 is the port Kconfig names for the transport. */
        uint16_t Port;
        /** The name the collector's certificate must be for, with its
         *  terminator, for a host that is an address or is not the name on
         *  the certificate. Empty is the name Kconfig gives, and the host
         *  where Kconfig gives none. Read only over TLS. */
        char TlsPeerName[SOLIDSYSLOG_MAX_HOST_SIZE];
    };

    /** Yours to define; a build that does not define it does not link. The
     *  logger calls it before the first record it sends, and again each
     *  time SolidSyslogZephyrLogger_GetCollectorVersion answers with a
     *  number it has not seen. It keeps what the call leaves, so the
     *  four fields change together, and a record that was waiting goes to
     *  the collector the logger holds when it is sent. Called on the thread
     *  that services the logger, so what it reads has to be safe against
     *  the application's own changes. */
    void SolidSyslogZephyrLogger_GetCollector(struct SolidSyslogZephyrLoggerCollector * collector);

    /** Yours to define; a build that does not define it does not link. A
     *  number the application moves once a change to its collector is in
     *  place, the device becoming able to send among them. The logger asks
     *  before each record it sends, on the thread that services it, so the
     *  answer has to be cheap. */
    uint32_t SolidSyslogZephyrLogger_GetCollectorVersion(void);

    /** Yours to define, in a build whose Kconfig has the logger ask whether
     *  the device captures; such a build that does not define it does not
     *  link. The logger calls it at each log, on the thread that logs, and
     *  at each service pass, on the thread that services it, so the answer
     *  may change while the device runs, and has to be cheap and safe on
     *  every thread that logs. It may be called before main.
     *  SolidSyslogConfig's GetCaptureState says what each state does to a
     *  record. A build that does not ask always captures. */
    enum SolidSyslogCaptureState SolidSyslogZephyrLogger_GetCaptureState(void);

    /** Yours to define, in a build whose Kconfig has the logger ask whether
     *  the store is ready; such a build that does not define it does not
     *  link. The logger calls it at each service pass, on the thread that
     *  services it, so the answer may change while the device runs and has
     *  to be cheap. While the answer is false a record waits in the buffer,
     *  and what the store is kept in is not read or written.
     *  SolidSyslogConfig's IsStoreReady has the detail. A build that does
     *  not ask uses its store from the first service pass. */
    bool SolidSyslogZephyrLogger_IsStoreReady(void);

    /** Yours to define, in a build whose Kconfig turns the timeQuality
     *  element on; a build that does not define it does not link. The logger
     *  calls it for each record, on the thread that logs, to ask how far the
     *  clock is to be trusted. SolidSyslogTimeQuality.h has the fields. */
    void SolidSyslogZephyrLogger_GetTimeQuality(struct SolidSyslogTimeQuality * timeQuality);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRLOGGER_H */
