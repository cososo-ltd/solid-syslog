/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <zephyr/app_memory/app_memdomain.h>

#include "SolidSyslogZephyrChannel.h"
#include "SolidSyslogZephyrLogger.h"
#include "SolidSyslogZephyrLoggerPrivate.h"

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

struct SolidSyslogChannel* SolidSyslogZephyrLogger_GetChannel(void)
{
    return ZephyrLoggerChannel_Instance;
}
