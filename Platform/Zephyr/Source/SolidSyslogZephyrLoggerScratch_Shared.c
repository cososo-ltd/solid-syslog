/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_SCRATCH_SHARED)

#include "SolidSyslogSharedScratch.h"
#include "SolidSyslogZephyrMutex.h"

static struct SolidSyslogMutex* ZephyrLoggerScratch_Mutex;
static struct SolidSyslogScratch* ZephyrLoggerScratch_Instance;

/* Every call formats in one buffer under a mutex: small stacks, and logging
 * threads wait on each other while they format. */
struct SolidSyslogScratch* SolidSyslogZephyrLoggerScratch_Create(void)
{
    ZephyrLoggerScratch_Mutex = SolidSyslogZephyrMutex_Create();
    ZephyrLoggerScratch_Instance = SolidSyslogSharedScratch_Create(ZephyrLoggerScratch_Mutex);
    return ZephyrLoggerScratch_Instance;
}

void SolidSyslogZephyrLoggerScratch_Destroy(void)
{
    SolidSyslogSharedScratch_Destroy(ZephyrLoggerScratch_Instance);
    SolidSyslogZephyrMutex_Destroy(ZephyrLoggerScratch_Mutex);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_SCRATCH_SHARED */
