/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRRESOLVERPRIVATE_H
#define SOLIDSYSLOGZEPHYRRESOLVERPRIVATE_H

#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogZephyrResolverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverDefinition.h"

struct SolidSyslogZephyrResolver
{
    struct SolidSyslogResolver Base;
};

void SolidSyslogZephyrResolver_Initialise(struct SolidSyslogResolver* base);
void SolidSyslogZephyrResolver_Cleanup(struct SolidSyslogResolver* base);

static inline void ZephyrResolver_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogResolverErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrResolverErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRRESOLVERPRIVATE_H */
