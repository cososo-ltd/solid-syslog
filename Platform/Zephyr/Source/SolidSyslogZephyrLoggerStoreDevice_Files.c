/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include "SolidSyslogFileBlockDevice.h"
#include "SolidSyslogZephyrFsFile.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FILES)

static struct SolidSyslogFile* ZephyrLoggerStoreDevice_File;
static struct SolidSyslogBlockDevice* ZephyrLoggerStoreDevice_Device;

struct SolidSyslogBlockDevice* SolidSyslogZephyrLoggerStoreDevice_Create(void)
{
    ZephyrLoggerStoreDevice_File = SolidSyslogZephyrFsFile_Create();
    ZephyrLoggerStoreDevice_Device = SolidSyslogFileBlockDevice_Create(
        ZephyrLoggerStoreDevice_File,
        CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_PATH_PREFIX,
        0U
    );
    return ZephyrLoggerStoreDevice_Device;
}

void SolidSyslogZephyrLoggerStoreDevice_Destroy(void)
{
    SolidSyslogFileBlockDevice_Destroy(ZephyrLoggerStoreDevice_Device);
    SolidSyslogZephyrFsFile_Destroy(ZephyrLoggerStoreDevice_File);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FILES */
