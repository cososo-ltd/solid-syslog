/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_THREAD)

#include <stddef.h>

#include <zephyr/kernel.h>

#include "SolidSyslog.h"
#include "SolidSyslogZephyrLogger.h"
#include "SolidSyslogZephyrSignalBuffer.h"

enum
{
    ZEPHYR_LOGGER_THREAD_RETRY_MILLISECONDS = 1000
};

/* It counts to one: a log that lands between a pass and the wait after it is
 * not missed, and a burst of logs asks for one pass. */
static K_SEM_DEFINE(ZephyrLoggerThread_Logged, 0, 1);

struct SolidSyslogBuffer* SolidSyslogZephyrLoggerThread_WrapBuffer(struct SolidSyslogBuffer* inner)
{
    return SolidSyslogZephyrSignalBuffer_Create(inner, &ZephyrLoggerThread_Logged);
}

void SolidSyslogZephyrLoggerThread_UnwrapBuffer(struct SolidSyslogBuffer* buffer)
{
    SolidSyslogZephyrSignalBuffer_Destroy(buffer);
}

/* For a change that lets a waiting record move, which no log announces. */
void SolidSyslogZephyrLoggerThread_Wake(void)
{
    k_sem_give(&ZephyrLoggerThread_Logged);
}

/* IDLE is ended by the next log. Anything else is a record waiting on the
 * sender or a logger that has halted, which no log ends, so the thread looks
 * again after a pause, or sooner if something is logged. */
void SolidSyslogZephyrLoggerThread_ServiceOnce(void)
{
    enum SolidSyslogServiceStatus status = SolidSyslog_Service(SolidSyslogZephyrLogger_Get());
    if (status == SOLIDSYSLOG_SERVICE_IDLE)
    {
        (void) k_sem_take(&ZephyrLoggerThread_Logged, K_FOREVER);
    }
    else if (status != SOLIDSYSLOG_SERVICE_READY)
    {
        (void) k_sem_take(&ZephyrLoggerThread_Logged, K_MSEC(ZEPHYR_LOGGER_THREAD_RETRY_MILLISECONDS));
    }
    else
    {
        /* READY: the next pass follows at once. */
    }
}

/* Target only: an entry point does not return, so no host test runs it. */
static void ZephyrLoggerThread_Run(void* unused1, void* unused2, void* unused3)
{
    (void) unused1;
    (void) unused2;
    (void) unused3;
    for (;;)
    {
        SolidSyslogZephyrLoggerThread_ServiceOnce();
    }
}

K_THREAD_DEFINE(
    SolidSyslogZephyrLoggerThread,
    CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_THREAD_STACK_SIZE,
    ZephyrLoggerThread_Run,
    NULL,
    NULL,
    NULL,
    CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_THREAD_PRIORITY,
    0,
    0
);

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_THREAD */
