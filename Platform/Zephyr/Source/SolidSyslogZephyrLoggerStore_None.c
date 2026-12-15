/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stdbool.h>

#include "SolidSyslogNullStore.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE)

struct SolidSyslogStore* SolidSyslogZephyrLoggerStore_Create(void)
{
    return SolidSyslogNullStore_Get();
}

void SolidSyslogZephyrLoggerStore_Destroy(void)
{
}

bool SolidSyslogZephyrLoggerStore_IsReady(void* context)
{
    (void) context;
    return true;
}

#endif /* !CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE */
