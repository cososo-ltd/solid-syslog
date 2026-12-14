/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <zephyr/storage/flash_map.h>

#include "SolidSyslogNorFlash.h"
#include "SolidSyslogNorFlashBlockDevice.h"
#include "SolidSyslogZephyrNorFlash.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FLASH)

static struct SolidSyslogNorFlash* ZephyrLoggerStoreDevice_Flash;
static struct SolidSyslogBlockDevice* ZephyrLoggerStoreDevice_Device;

/* The partition is the store's, all of it. */
struct SolidSyslogBlockDevice* SolidSyslogZephyrLoggerStoreDevice_Create(void)
{
    const struct SolidSyslogZephyrNorFlashConfig flashConfig = {
        .PartitionId = DT_PARTITION_ID(DT_CHOSEN(solidsyslog_store_partition)),
    };
    ZephyrLoggerStoreDevice_Flash = SolidSyslogZephyrNorFlash_Create(&flashConfig);
    const struct SolidSyslogNorFlashBlockDeviceConfig deviceConfig = {
        .Flash = ZephyrLoggerStoreDevice_Flash,
        .BlockCount = SolidSyslogNorFlash_GetBlockCount(ZephyrLoggerStoreDevice_Flash),
    };
    ZephyrLoggerStoreDevice_Device = SolidSyslogNorFlashBlockDevice_Create(&deviceConfig);
    return ZephyrLoggerStoreDevice_Device;
}

void SolidSyslogZephyrLoggerStoreDevice_Destroy(void)
{
    SolidSyslogNorFlashBlockDevice_Destroy(ZephyrLoggerStoreDevice_Device);
    SolidSyslogZephyrNorFlash_Destroy(ZephyrLoggerStoreDevice_Flash);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FLASH */
