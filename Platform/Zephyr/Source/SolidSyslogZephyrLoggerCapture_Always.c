/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include "SolidSyslogCaptureState.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ASKS_CAPTURE_STATE)

/* For a build whose Kconfig does not have the logger ask. */
enum SolidSyslogCaptureState SolidSyslogZephyrLoggerCapture_GetState(void* context)
{
    (void) context;
    return SOLIDSYSLOG_CAPTURE_ON;
}

#endif /* !CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ASKS_CAPTURE_STATE */
