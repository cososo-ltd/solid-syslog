/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A NorFlash over a partition of Zephyr's flash map, for a
 *  SolidSyslogNorFlashBlockDevice. */
#ifndef SOLIDSYSLOGZEPHYRNORFLASH_H
#define SOLIDSYSLOGZEPHYRNORFLASH_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

struct SolidSyslogNorFlash;

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogZephyrNorFlashConfig
    {
        /** The partition, as flash_area_open takes it. */
        uint8_t PartitionId;
    };

    struct SolidSyslogNorFlash* SolidSyslogZephyrNorFlash_Create(const struct SolidSyslogZephyrNorFlashConfig* config);

    /** Release the pool slot. The partition is not touched. */
    void SolidSyslogZephyrNorFlash_Destroy(struct SolidSyslogNorFlash * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRNORFLASH_H */
