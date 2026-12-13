/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogTimeQualitySd.h"
#include "SolidSyslogZephyrLogger.h"
#include "SolidSyslogZephyrLoggerPrivate.h"

struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerTimeQuality_Create(void)
{
    return SolidSyslogTimeQualitySd_Create(SolidSyslogZephyrLogger_GetTimeQuality);
}
