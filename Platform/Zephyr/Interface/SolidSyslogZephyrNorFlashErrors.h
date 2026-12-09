/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Error codes and Source identity for the ZephyrNorFlash. */
#ifndef SOLIDSYSLOGZEPHYRNORFLASHERRORS_H
#define SOLIDSYSLOGZEPHYRNORFLASHERRORS_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Detail codes for events whose Source is SolidSyslogZephyrNorFlashErrorSource.
     *  A handler reads these off event->Detail after matching event->Source; the
     *  members name their own fault. */
    enum SolidSyslogZephyrNorFlashErrors
    {
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_POOL_EXHAUSTED,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_UNKNOWN_DESTROY,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_NULL_CONFIG,
        /** flash_area_open did not open the partition, for a reason other
         *  than DEVICE_NOT_READY. The code it answered is the event's native
         *  code. */
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_OPENED,
        /** The device's erased bytes do not read as 0xFF. */
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASED_VALUE_NOT_ALL_ONES,
        /** The device writes in units of more than one byte. */
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_WRITE_BLOCK_NOT_ONE_BYTE,
        /** The device needs no erase before a write, so it is not a NOR
         *  flash. */
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_NO_EXPLICIT_ERASE,
        /** The partition starts or ends within a page of the device's
         *  layout, or reaches past the device's end. */
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_WHOLE_PAGES,
        /** The pages of the partition are not all one size. */
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PAGES_DIFFER,
        /** The partition's flash device is not ready, as one whose driver
         *  did not start is not. Raised under
         *  SOLIDSYSLOG_CAT_NOR_FLASH_IO_FAILED, as are the three after it,
         *  each with the code Zephyr answered as the event's native code. */
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_DEVICE_NOT_READY,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_READ_FAILED,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PROGRAM_FAILED,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASE_FAILED,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_MAX /**< One past the last code; never emitted. Bounds the range for iteration. */
    };

    /** The detail's name, read beside the category's: POOL_EXHAUSTED for
     *  SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_POOL_EXHAUSTED. NULL for a code outside the enum. */
    const char* SolidSyslogZephyrNorFlashErrors_Name(int32_t detail);

    /** The identity for events raised by a ZephyrNorFlash. A handler matches by
     *  address (event->Source == &SolidSyslogZephyrNorFlashErrorSource), then reads
     *  event->Detail as an enum SolidSyslogZephyrNorFlashErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrNorFlashErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRNORFLASHERRORS_H */
