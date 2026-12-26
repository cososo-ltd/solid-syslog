/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if !defined(CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_LOG) && \
    !defined(CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_APPLICATION)

/* For a build whose Kconfig has the logger install no handler: whichever one
 * is in place stays, which is Core's silent one until the application
 * installs its own. */
void SolidSyslogZephyrLoggerErrorHandler_Install(void)
{
}

#endif /* neither handler */
