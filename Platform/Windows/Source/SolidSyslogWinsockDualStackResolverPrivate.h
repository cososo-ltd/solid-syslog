/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGWINSOCKDUALSTACKRESOLVERPRIVATE_H
#define SOLIDSYSLOGWINSOCKDUALSTACKRESOLVERPRIVATE_H

#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogWinsockDualStackResolverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverDefinition.h"

struct SolidSyslogWinsockDualStackResolver
{
    struct SolidSyslogResolver Base;
};

void SolidSyslogWinsockDualStackResolver_Initialise(struct SolidSyslogResolver* base);
void SolidSyslogWinsockDualStackResolver_Cleanup(struct SolidSyslogResolver* base);

static inline void WinsockDualStackResolver_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogResolverErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogWinsockDualStackResolverErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGWINSOCKDUALSTACKRESOLVERPRIVATE_H */
