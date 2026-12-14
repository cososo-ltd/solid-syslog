/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_THREAD)

/* For a build whose application calls SolidSyslog_Service itself: nothing
 * waits to be woken, so the buffer is used as it is. */
struct SolidSyslogBuffer* SolidSyslogZephyrLoggerThread_WrapBuffer(struct SolidSyslogBuffer* inner)
{
    return inner;
}

void SolidSyslogZephyrLoggerThread_UnwrapBuffer(struct SolidSyslogBuffer* buffer)
{
    (void) buffer;
}

void SolidSyslogZephyrLoggerThread_Stop(void)
{
}

void SolidSyslogZephyrLoggerThread_Wake(void)
{
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_THREAD */
