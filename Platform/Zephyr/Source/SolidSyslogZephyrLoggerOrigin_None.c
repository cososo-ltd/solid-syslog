/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stddef.h>

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ORIGIN)

/* For a build whose Kconfig leaves the origin element out. */
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerOrigin_Create(void)
{
    return NULL;
}

void SolidSyslogZephyrLoggerOrigin_Destroy(struct SolidSyslogStructuredData* origin)
{
    (void) origin;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ORIGIN */
