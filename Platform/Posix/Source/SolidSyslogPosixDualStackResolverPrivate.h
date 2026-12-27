/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGPOSIXDUALSTACKRESOLVERPRIVATE_H
#define SOLIDSYSLOGPOSIXDUALSTACKRESOLVERPRIVATE_H

#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogPosixDualStackResolverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverDefinition.h"

struct SolidSyslogPosixDualStackResolver
{
    struct SolidSyslogResolver Base;
};

void SolidSyslogPosixDualStackResolver_Initialise(struct SolidSyslogResolver* base);
void SolidSyslogPosixDualStackResolver_Cleanup(struct SolidSyslogResolver* base);

static inline void PosixDualStackResolver_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogResolverErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogPosixDualStackResolverErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGPOSIXDUALSTACKRESOLVERPRIVATE_H */
