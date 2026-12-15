/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/sys/atomic.h>

#include "SolidSyslogBlockStore.h"
#include "SolidSyslogZephyrLogger.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE)

static struct SolidSyslogStore* ZephyrLoggerStore_Store;
static atomic_t ZephyrLoggerStore_Ready = ATOMIC_INIT(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_BOOT_STORE_READY);

struct SolidSyslogStore* SolidSyslogZephyrLoggerStore_Create(void)
{
    const struct SolidSyslogBlockStoreConfig config = {
        .BlockDevice = SolidSyslogZephyrLoggerStoreDevice_Create(),
        .MaxBlocks = (size_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_MAX_BLOCKS,
        .GetDiscardPolicy = SolidSyslogZephyrLogger_GetDiscardPolicy,
        .SecurityPolicy = SolidSyslogZephyrLoggerStorePolicy_Create(),
    };
    (void) atomic_set(&ZephyrLoggerStore_Ready, (atomic_val_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_BOOT_STORE_READY);
    ZephyrLoggerStore_Store = SolidSyslogBlockStore_Create(&config);
    return ZephyrLoggerStore_Store;
}

void SolidSyslogZephyrLoggerStore_Destroy(void)
{
    SolidSyslogBlockStore_Destroy(ZephyrLoggerStore_Store);
    SolidSyslogZephyrLoggerStorePolicy_Destroy();
    SolidSyslogZephyrLoggerStoreDevice_Destroy();
}

void SolidSyslogZephyrLogger_SetStoreReady(bool isReady)
{
    (void) atomic_set(&ZephyrLoggerStore_Ready, (atomic_val_t) isReady);
    SolidSyslogZephyrLoggerThread_Wake();
}

bool SolidSyslogZephyrLoggerStore_IsReady(void* context)
{
    (void) context;
    return atomic_get(&ZephyrLoggerStore_Ready) != 0;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE */
