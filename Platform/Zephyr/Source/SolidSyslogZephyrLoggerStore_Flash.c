/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stddef.h>

#include <zephyr/storage/flash_map.h>

#include "SolidSyslogBlockStore.h"
#include "SolidSyslogNorFlash.h"
#include "SolidSyslogNorFlashBlockDevice.h"
#include "SolidSyslogZephyrNorFlash.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FLASH)

static struct SolidSyslogNorFlash* ZephyrLoggerStore_Flash;
static struct SolidSyslogBlockDevice* ZephyrLoggerStore_Device;
static struct SolidSyslogStore* ZephyrLoggerStore_Store;

/* The partition is the store's, all of it. */
struct SolidSyslogStore* SolidSyslogZephyrLoggerStore_Create(void)
{
    const struct SolidSyslogZephyrNorFlashConfig flashConfig = {
        .PartitionId = DT_PARTITION_ID(DT_CHOSEN(solidsyslog_store_partition)),
    };
    ZephyrLoggerStore_Flash = SolidSyslogZephyrNorFlash_Create(&flashConfig);
    const struct SolidSyslogNorFlashBlockDeviceConfig deviceConfig = {
        .Flash = ZephyrLoggerStore_Flash,
        .BlockCount = SolidSyslogNorFlash_GetBlockCount(ZephyrLoggerStore_Flash),
    };
    ZephyrLoggerStore_Device = SolidSyslogNorFlashBlockDevice_Create(&deviceConfig);
    const struct SolidSyslogBlockStoreConfig storeConfig = {
        .BlockDevice = ZephyrLoggerStore_Device,
        .MaxBlocks = (size_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_MAX_BLOCKS,
        .GetDiscardPolicy = SolidSyslogZephyrLogger_GetDiscardPolicy,
    };
    ZephyrLoggerStore_Store = SolidSyslogBlockStore_Create(&storeConfig);
    return ZephyrLoggerStore_Store;
}

void SolidSyslogZephyrLoggerStore_Destroy(void)
{
    SolidSyslogBlockStore_Destroy(ZephyrLoggerStore_Store);
    SolidSyslogNorFlashBlockDevice_Destroy(ZephyrLoggerStore_Device);
    SolidSyslogZephyrNorFlash_Destroy(ZephyrLoggerStore_Flash);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FLASH */
