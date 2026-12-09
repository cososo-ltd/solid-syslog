/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrNorFlashPrivate.h"

#if !defined(SOLIDSYSLOG_ZEPHYR_FLASH_REPORTS_READBACK)

#include <stdbool.h>

#include <zephyr/drivers/flash.h>

/* For a Zephyr whose drivers have no way to say an erased byte reads back as
 * anything but the erased value. */
bool SolidSyslogZephyrNorFlash_ErasedBytesReadBack(const struct flash_parameters* parameters)
{
    (void) parameters;
    return true;
}

#endif /* SOLIDSYSLOG_ZEPHYR_FLASH_REPORTS_READBACK */
