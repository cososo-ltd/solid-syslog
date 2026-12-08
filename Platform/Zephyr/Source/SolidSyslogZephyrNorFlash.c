/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrNorFlash.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNorFlashDefinition.h"
#include "SolidSyslogNullNorFlash.h"
#include "SolidSyslogZephyrNorFlashErrors.h"
#include "SolidSyslogZephyrNorFlashPrivate.h"

#include <zephyr/storage/flash_map.h>

const struct SolidSyslogErrorSource SolidSyslogZephyrNorFlashErrorSource = {
    "ZephyrNorFlash",
    SolidSyslogZephyrNorFlashErrors_Name
};

static inline struct SolidSyslogZephyrNorFlash* ZephyrNorFlash_SelfFromBase(struct SolidSyslogNorFlash* base);

bool SolidSyslogZephyrNorFlash_Initialise(struct SolidSyslogNorFlash* base, uint8_t partitionId)
{
    struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
    self->Base = *SolidSyslogNullNorFlash_Get();
    (void) flash_area_open(partitionId, &self->Partition);
    return true;
}

static inline struct SolidSyslogZephyrNorFlash* ZephyrNorFlash_SelfFromBase(struct SolidSyslogNorFlash* base)
{
    return (struct SolidSyslogZephyrNorFlash*) base;
}

void SolidSyslogZephyrNorFlash_Cleanup(struct SolidSyslogNorFlash* base)
{
    *base = *SolidSyslogNullNorFlash_Get();
}
