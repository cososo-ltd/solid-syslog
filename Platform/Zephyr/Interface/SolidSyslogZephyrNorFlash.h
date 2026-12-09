/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A NorFlash over a partition of Zephyr's flash map, for a
 *  SolidSyslogNorFlashBlockDevice. It works through Zephyr's driver for
 *  whichever flash device the partition is on, and refuses at Create a device
 *  the driver does not describe as the NOR flash the block device needs. */
#ifndef SOLIDSYSLOGZEPHYRNORFLASH_H
#define SOLIDSYSLOGZEPHYRNORFLASH_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

struct SolidSyslogNorFlash;

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogZephyrNorFlashConfig
    {
        /** The partition's id, as flash_area_open takes it: PARTITION_ID of
         *  its node label, for a partition the devicetree describes. */
        uint8_t PartitionId;
    };

    /** Open the partition and learn its blocks from the layout its device's
     *  driver reports.
     *
     *  A block of the NorFlash is one page of that layout, and the blocks run
     *  from the start of the partition, as many as it holds. Create asks the
     *  driver what it needs to know, and neither reads nor writes the device.
     *
     *  Refused, each reported as SOLIDSYSLOG_CAT_BAD_CONFIG:
     *   - a NULL @p config;
     *   - a partition flash_area_open does not open, with the code it
     *     answered as the event's native code;
     *   - a device whose erased bytes do not read as 0xFF. A driver that
     *     erases to 0xFF and reads something else back says so only from
     *     Zephyr 4.5, and before that such a device is not refused;
     *   - a device that writes in units of more than one byte;
     *   - a device that needs no erase before a write;
     *   - a partition that starts or ends within a page, or reaches past the
     *     end of its device;
     *   - a partition whose pages are not all one size.
     *
     *  A device that is not ready, as one whose driver did not start is not,
     *  is reported as SOLIDSYSLOG_CAT_NOR_FLASH_IO_FAILED.
     *
     *  Every one of those returns SolidSyslogNullNorFlash, as an exhausted pool
     *  does, reported as SOLIDSYSLOG_CAT_POOL_EXHAUSTED. event->Detail is an
     *  enum SolidSyslogZephyrNorFlashErrors saying which.
     *
     *  Once created, a Read, a Program or an Erase that Zephyr fails answers
     *  false and is reported as SOLIDSYSLOG_CAT_NOR_FLASH_IO_FAILED, with the
     *  code Zephyr answered as the event's native code. A span that leaves
     *  the partition is one of those. A span that leaves its block and stays
     *  in the partition is not checked: the NorFlash role makes it the
     *  caller's to keep within a block.
     *
     *  What the NorFlash role requires and the driver does not say, so that
     *  it is the integrator's to confirm of the device and its driver:
     *   - That a byte already programmed can be programmed again before its
     *     block is erased.
     *   - That every call returns in bounded time. The time a call takes is
     *     the driver's, and the flash puts no limit of its own on it. */
    struct SolidSyslogNorFlash* SolidSyslogZephyrNorFlash_Create(const struct SolidSyslogZephyrNorFlashConfig* config);

    /** Release the pool slot. The partition is not touched. */
    void SolidSyslogZephyrNorFlash_Destroy(struct SolidSyslogNorFlash * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRNORFLASH_H */
