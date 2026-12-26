/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stdbool.h>

#include "SolidSyslogZephyrLogger.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ASKS_STORE_READY)

bool SolidSyslogZephyrLoggerStoreReadiness_IsReady(void* context)
{
    (void) context;
    return SolidSyslogZephyrLogger_IsStoreReady();
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ASKS_STORE_READY */
