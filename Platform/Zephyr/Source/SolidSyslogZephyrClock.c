/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrClock.h"

#include "SolidSyslogTimestamp.h"

void SolidSyslogZephyr_GetTimestamp(struct SolidSyslogTimestamp* timestamp)
{
    *timestamp = (struct SolidSyslogTimestamp) {0};
}
