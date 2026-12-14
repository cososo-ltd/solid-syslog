/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_CHANNEL)

/* For a build whose Kconfig leaves the channel out. SolidSyslogZephyrLogger_GetChannel
 * is not defined here, so an application that calls it does not link. */
void SolidSyslogZephyrLoggerChannel_Create(struct SolidSyslog* logger)
{
    (void) logger;
}

void SolidSyslogZephyrLoggerChannel_Destroy(void)
{
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_CHANNEL */
