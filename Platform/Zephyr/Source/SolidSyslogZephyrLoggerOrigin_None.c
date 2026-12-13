/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <stddef.h>

#include "SolidSyslogZephyrLoggerPrivate.h"

/* For a build whose Kconfig leaves the origin element out. */
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerOrigin_Create(void)
{
    return NULL;
}
