/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include "SolidSyslogTimeQualitySd.h"
#include "SolidSyslogZephyrLogger.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TIME_QUALITY)

struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerTimeQuality_Create(void)
{
    return SolidSyslogTimeQualitySd_Create(SolidSyslogZephyrLogger_GetTimeQuality);
}

void SolidSyslogZephyrLoggerTimeQuality_Destroy(struct SolidSyslogStructuredData* timeQuality)
{
    SolidSyslogTimeQualitySd_Destroy(timeQuality);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TIME_QUALITY */
