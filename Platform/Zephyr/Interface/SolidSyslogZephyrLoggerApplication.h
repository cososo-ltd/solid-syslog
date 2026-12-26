/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  What the logger the pack wires from Kconfig asks of the application. What
 *  is settled when the application is built is in Kconfig. What is known only
 *  once the device runs the logger asks for, by calling the functions this
 *  header declares, which the application defines under these names. The
 *  application holds each answer, and one that changes needs no call to say
 *  so: the logger asks again before it next sends, and its service thread
 *  looks each second while a record waits. The collector is the one answer
 *  the logger keeps between askings, and
 *  SolidSyslogZephyrLogger_GetCollectorVersion is how it learns to ask
 *  again. Every function here is the application's to define; the pack
 *  defines none of them. */
#ifndef SOLIDSYSLOGZEPHYRLOGGERAPPLICATION_H
#define SOLIDSYSLOGZEPHYRLOGGERAPPLICATION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogCaptureState.h"
#include "SolidSyslogEndpoint.h"
#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorEvent;
    struct SolidSyslogStructuredData;
    struct SolidSyslogTimeQuality;

    /** The transports Kconfig can build into the logger. */
    enum SolidSyslogZephyrLoggerTransport
    {
        SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_UDP,
        SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TCP,
        SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TLS,
        SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX /**< One past the last transport; never selected. */
    };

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
     *  calls it as each record is made, to ask how far the clock is to be
     *  trusted. A record is made on the thread that logs it, and one of the
     *  logger's own on the thread that services it, so the calls can
     *  overlap. SolidSyslogTimeQuality.h has the fields. */
    void SolidSyslogZephyrLogger_GetTimeQuality(struct SolidSyslogTimeQuality * timeQuality);

    /** Yours to define, in a build whose Kconfig counts structured data of
     *  the application's own; such a build that does not define it does not
     *  link. The logger calls it once for each index below
     *  CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT while it is created,
     *  which is before main, and every record then carries what it answered
     *  with, after the logger's own elements and in index order. Each object
     *  has to exist by then and for as long as the logger does. Its Format
     *  runs as each record is made, so what it writes is read then. A NULL
     *  is reported as SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_STRUCTURED_DATA_MISSING,
     *  and records go without that element.
     *  SolidSyslogStructuredDataDefinition.h has the object, and says which
     *  threads its Format runs on. */
    struct SolidSyslogStructuredData* SolidSyslogZephyrLogger_GetStructuredData(size_t index);

    /** Yours to define, in a build whose Kconfig gives SolidSyslog's faults
     *  to the application; such a build that does not define it does not
     *  link. The logger installs it before it creates anything, so it is
     *  called for a fault met while the logger is created, which is before
     *  main, as well as for every fault after. It is called on the thread
     *  that met the fault, in supervisor mode, and must not call back into
     *  SolidSyslog: SolidSyslogErrorHandler in SolidSyslogError.h has the
     *  contract. The event is valid only for the call. */
    void SolidSyslogZephyrLogger_HandleError(const struct SolidSyslogErrorEvent* event);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRLOGGERAPPLICATION_H */
