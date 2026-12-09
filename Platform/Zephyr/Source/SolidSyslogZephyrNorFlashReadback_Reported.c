/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <stdbool.h>

#include "SolidSyslogZephyrNorFlashPrivate.h"

#include <zephyr/drivers/flash.h>

/* For a Zephyr whose drivers say whether an erased byte reads back as the
 * erased value. */
bool SolidSyslogZephyrNorFlash_ErasedBytesReadBack(const struct flash_parameters* parameters)
{
    return flash_params_erase_value_readable(parameters);
}
