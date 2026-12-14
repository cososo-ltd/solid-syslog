/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TIME_QUALITY)

#include <stddef.h>

/* For a build whose Kconfig leaves the timeQuality element out. */
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerTimeQuality_Create(void)
{
    return NULL;
}

void SolidSyslogZephyrLoggerTimeQuality_Destroy(struct SolidSyslogStructuredData* timeQuality)
{
    (void) timeQuality;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TIME_QUALITY */
