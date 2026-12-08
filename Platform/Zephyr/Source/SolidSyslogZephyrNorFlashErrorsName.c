/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrNorFlashErrors.h"

#include <stdint.h>

#include "SolidSyslogErrorName.h"

/* Indexed by the enum, so no name can shift; a code without one is NULL. */
const char* SolidSyslogZephyrNorFlashErrors_Name(int32_t detail)
{
    static const char* const names[SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_MAX] = {
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_POOL_EXHAUSTED] = "POOL_EXHAUSTED",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_UNKNOWN_DESTROY] = "UNKNOWN_DESTROY",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_READ_FAILED] = "READ_FAILED",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PROGRAM_FAILED] = "PROGRAM_FAILED",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASE_FAILED] = "ERASE_FAILED",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_NULL_CONFIG] = "NULL_CONFIG",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_OPENED] = "PARTITION_NOT_OPENED",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_DEVICE_NOT_READY] = "DEVICE_NOT_READY",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASED_VALUE_NOT_ALL_ONES] = "ERASED_VALUE_NOT_ALL_ONES",
        [SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_WRITE_BLOCK_NOT_ONE_BYTE] = "WRITE_BLOCK_NOT_ONE_BYTE",
    };

    return SolidSyslogErrorName_Lookup(names, (int32_t) SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_MAX, detail);
}
