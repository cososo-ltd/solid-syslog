/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stddef.h>

#include "SolidSyslogBlockStore.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE)

static struct SolidSyslogStore* ZephyrLoggerStore_Store;

struct SolidSyslogStore* SolidSyslogZephyrLoggerStore_Create(void)
{
    const struct SolidSyslogBlockStoreConfig config = {
        .BlockDevice = SolidSyslogZephyrLoggerStoreDevice_Create(),
        .MaxBlocks = (size_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_MAX_BLOCKS,
        .GetDiscardPolicy = SolidSyslogZephyrLogger_GetDiscardPolicy,
        .SecurityPolicy = SolidSyslogZephyrLoggerStorePolicy_Create(),
    };
    ZephyrLoggerStore_Store = SolidSyslogBlockStore_Create(&config);
    return ZephyrLoggerStore_Store;
}

void SolidSyslogZephyrLoggerStore_Destroy(void)
{
    SolidSyslogBlockStore_Destroy(ZephyrLoggerStore_Store);
    SolidSyslogZephyrLoggerStorePolicy_Destroy();
    SolidSyslogZephyrLoggerStoreDevice_Destroy();
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE */
