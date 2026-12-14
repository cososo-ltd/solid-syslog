/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_SCRATCH_SHARED)

#include "SolidSyslogStackScratch.h"

/* Each call formats on its caller's stack: no contention, and every logging
 * thread's stack has to hold a record. */
struct SolidSyslogScratch* SolidSyslogZephyrLoggerScratch_Create(void)
{
    return SolidSyslogStackScratch_Get();
}

void SolidSyslogZephyrLoggerScratch_Destroy(void)
{
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_SCRATCH_SHARED */
