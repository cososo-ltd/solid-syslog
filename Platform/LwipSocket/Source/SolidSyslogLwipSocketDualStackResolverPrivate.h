/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVERPRIVATE_H
#define SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVERPRIVATE_H

#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogLwipSocketDualStackResolverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverDefinition.h"

struct SolidSyslogLwipSocketDualStackResolver
{
    struct SolidSyslogResolver Base;
};

void SolidSyslogLwipSocketDualStackResolver_Initialise(struct SolidSyslogResolver* base);
void SolidSyslogLwipSocketDualStackResolver_Cleanup(struct SolidSyslogResolver* base);

static inline void LwipSocketDualStackResolver_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogResolverErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogLwipSocketDualStackResolverErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVERPRIVATE_H */
