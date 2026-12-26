/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

/* This file builds to nothing where Kconfig has the application add
 * structured data of its own. */
#if !defined(CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT) || (CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT == 0)

/* For a build whose application adds none: nothing is asked for, so the
 * application defines nothing. */
void SolidSyslogZephyrLoggerStructuredData_Get(struct SolidSyslogStructuredData** elements)
{
    (void) elements;
}

#endif /* CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT == 0 */
