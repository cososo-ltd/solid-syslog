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
        /** SolidSyslogZephyrLogger_SelectTransport named a transport Kconfig
         *  did not build. The transport in use is unchanged. */
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT,
        SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_MAX /**< One past the last code; never emitted. Bounds the range for iteration. */
    };

    /** The detail's name, read beside the category's: TRANSPORT_NOT_BUILT for
     *  SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT. NULL for a code outside the enum. */
    const char* SolidSyslogZephyrLoggerErrors_Name(int32_t detail);

    /** The identity for events raised by the logger the pack wires. A handler
     *  matches by address (event->Source == &SolidSyslogZephyrLoggerErrorSource),
     *  then reads event->Detail as an enum SolidSyslogZephyrLoggerErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrLoggerErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRLOGGERERRORS_H */
