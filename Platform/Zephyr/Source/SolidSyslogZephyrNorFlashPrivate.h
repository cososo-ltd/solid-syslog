/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRNORFLASHPRIVATE_H
#define SOLIDSYSLOGZEPHYRNORFLASHPRIVATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNorFlashDefinition.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrNorFlashErrors.h"

#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>

struct SolidSyslogZephyrNorFlash
{
    struct SolidSyslogNorFlash Base;
    const struct flash_area* Partition;
    size_t BlockSize;
    size_t BlockCount;
};

/* False, and reported, for a partition the flash cannot be over. */
bool SolidSyslogZephyrNorFlash_Initialise(struct SolidSyslogNorFlash* base, uint8_t partitionId);
void SolidSyslogZephyrNorFlash_Cleanup(struct SolidSyslogNorFlash* base);

/* Whether an erased byte reads back as the erased value. One body is
 * built, by SOLIDSYSLOG_ZEPHYR_FLASH_REPORTS_READBACK, which the build defines
 * for a Zephyr whose drivers say. */
bool SolidSyslogZephyrNorFlash_ErasedBytesReadBack(const struct flash_parameters* parameters);

static inline void ZephyrNorFlash_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogZephyrNorFlashErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrNorFlashErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRNORFLASHPRIVATE_H */
