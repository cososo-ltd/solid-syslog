/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include "SolidSyslogError.h"
#include "SolidSyslogZephyrLoggerApplication.h"

#include <stddef.h>

#if defined(CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_APPLICATION)

static void ZephyrLoggerErrorHandler_GiveToApplication(void* context, const struct SolidSyslogErrorEvent* event);

/* For a build whose Kconfig gives SolidSyslog's faults to the application. */
void SolidSyslogZephyrLoggerErrorHandler_Install(void)
{
    SolidSyslog_SetErrorHandler(ZephyrLoggerErrorHandler_GiveToApplication, NULL);
}

static void ZephyrLoggerErrorHandler_GiveToApplication(void* context, const struct SolidSyslogErrorEvent* event)
{
    (void) context;
    SolidSyslogZephyrLogger_HandleError(event);
}

#endif /* CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_APPLICATION */
