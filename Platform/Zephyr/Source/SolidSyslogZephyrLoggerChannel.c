/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_CHANNEL)

#include <zephyr/app_memory/app_memdomain.h>

#include "SolidSyslogZephyrChannel.h"
#include "SolidSyslogZephyrLogger.h"

/* In the channels' partition, so a thread in user mode can read the handle. */
K_APP_BMEM(SolidSyslogZephyrChannelPartition)
static struct SolidSyslogChannel* ZephyrLoggerChannel_Instance;

void SolidSyslogZephyrLoggerChannel_Create(struct SolidSyslog* logger)
{
    const struct SolidSyslogZephyrChannelConfig config = {
        .Logger = logger,
        .GetAppName = SolidSyslogZephyrLogger_WriteAppName,
    };
    ZephyrLoggerChannel_Instance = SolidSyslogZephyrChannel_Create(&config);
}

void SolidSyslogZephyrLoggerChannel_Destroy(void)
{
    SolidSyslogZephyrChannel_Destroy(ZephyrLoggerChannel_Instance);
    ZephyrLoggerChannel_Instance = NULL;
}

struct SolidSyslogChannel* SolidSyslogZephyrLogger_GetChannel(void)
{
    return ZephyrLoggerChannel_Instance;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_CHANNEL */
