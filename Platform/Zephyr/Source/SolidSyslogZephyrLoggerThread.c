/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <zephyr/kernel.h>

#include "SolidSyslog.h"
#include "SolidSyslogZephyrLogger.h"
#include "SolidSyslogZephyrLoggerPrivate.h"
#include "SolidSyslogZephyrSignalBuffer.h"

/* It counts to one: a log that lands between a pass and the wait after it is
 * not missed, and a burst of logs asks for one pass. */
static K_SEM_DEFINE(ZephyrLoggerThread_Logged, 0, 1);

struct SolidSyslogBuffer* SolidSyslogZephyrLoggerThread_WrapBuffer(struct SolidSyslogBuffer* inner)
{
    return SolidSyslogZephyrSignalBuffer_Create(inner, &ZephyrLoggerThread_Logged);
}

void SolidSyslogZephyrLoggerThread_ServiceOnce(void)
{
    if (SolidSyslog_Service(SolidSyslogZephyrLogger_Get()) != SOLIDSYSLOG_SERVICE_READY)
    {
        (void) k_sem_take(&ZephyrLoggerThread_Logged, K_FOREVER);
    }
}
