/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Error codes and Source identity for the logger the pack wires. */
#ifndef SOLIDSYSLOGZEPHYRLOGGERERRORS_H
#define SOLIDSYSLOGZEPHYRLOGGERERRORS_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Detail codes for events whose Source is SolidSyslogZephyrLoggerErrorSource.
     *  A handler reads these off event->Detail after matching event->Source. */
    enum SolidSyslogZephyrLoggerErrors
    {
        /** The application's answer to SolidSyslogZephyrLogger_GetCollector
         *  named a transport Kconfig did not build, or none at all. The
         *  transport Kconfig names is used. Raised each time the logger takes
         *  such an answer, which is once for each version of it. */
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT,
        /** The application's answer to SolidSyslogZephyrLogger_GetStructuredData
         *  was NULL for an index Kconfig counts. Records go without that
         *  element. Raised once for each such index, while the logger is
         *  created. */
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_STRUCTURED_DATA_MISSING,
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_MAX /**< One past the last code; never emitted. Bounds the range for iteration. */
    };

    /** The detail's name, read beside the category's: TRANSPORT_NOT_BUILT for
     *  SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT, and each of the others likewise. NULL
     *  for a code outside the enum. */
    const char* SolidSyslogZephyrLoggerErrors_Name(int32_t detail);

    /** The identity for events raised by the logger the pack wires. A handler
     *  matches by address (event->Source == &SolidSyslogZephyrLoggerErrorSource),
     *  then reads event->Detail as an enum SolidSyslogZephyrLoggerErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrLoggerErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRLOGGERERRORS_H */
