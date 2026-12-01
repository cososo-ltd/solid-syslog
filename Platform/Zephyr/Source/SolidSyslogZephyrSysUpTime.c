/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrSysUpTime.h"

#include <stdint.h>

#include <zephyr/kernel.h>

uint32_t SolidSyslogZephyr_GetSysUpTime(void)
{
    return (uint32_t) k_uptime_get() / 10U;
}
