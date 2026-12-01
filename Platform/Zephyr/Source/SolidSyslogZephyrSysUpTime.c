/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrSysUpTime.h"

#include <stdint.h>

#include <zephyr/kernel.h>

enum
{
    ZEPHYR_MILLISECONDS_PER_HUNDREDTH = 10
};

uint32_t SolidSyslogZephyr_GetSysUpTime(void)
{
    uint64_t milliseconds = (uint64_t) k_uptime_get();
    uint64_t hundredths = milliseconds / (uint64_t) ZEPHYR_MILLISECONDS_PER_HUNDREDTH;
    return (uint32_t) hundredths;
}
