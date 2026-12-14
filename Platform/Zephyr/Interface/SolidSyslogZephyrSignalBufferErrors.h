/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Error codes and Source identity for the ZephyrSignalBuffer. */
#ifndef SOLIDSYSLOGZEPHYRSIGNALBUFFERERRORS_H
#define SOLIDSYSLOGZEPHYRSIGNALBUFFERERRORS_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Detail codes for events whose Source is SolidSyslogZephyrSignalBufferErrorSource.
     *  A handler reads these off event->Detail after matching event->Source; the
     *  members name their own fault. */
    enum SolidSyslogZephyrSignalBufferErrors
    {
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_POOL_EXHAUSTED,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_NULL_INNER,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_NULL_SIGNAL,
        SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_MAX /**< One past the last code; never emitted. Bounds the range for iteration. */
    };

    /** The detail's name, read beside the category's: POOL_EXHAUSTED for
     *  SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_POOL_EXHAUSTED. NULL for a code outside the enum. */
    const char* SolidSyslogZephyrSignalBufferErrors_Name(int32_t detail);

    /** The identity for events raised by a ZephyrSignalBuffer. A handler matches by
     *  address (event->Source == &SolidSyslogZephyrSignalBufferErrorSource), then reads
     *  event->Detail as an enum SolidSyslogZephyrSignalBufferErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrSignalBufferErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRSIGNALBUFFERERRORS_H */
