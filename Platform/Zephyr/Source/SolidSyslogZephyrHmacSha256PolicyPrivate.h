/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRHMACSHA256POLICYPRIVATE_H
#define SOLIDSYSLOGZEPHYRHMACSHA256POLICYPRIVATE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogZephyrHmacSha256Policy.h"
#include "SolidSyslogZephyrHmacSha256PolicyErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSecurityPolicyDefinition.h"

struct SolidSyslogZephyrHmacSha256Policy
{
    struct SolidSyslogSecurityPolicy Base;
    struct SolidSyslogZephyrHmacSha256PolicyConfig Config;
    bool FaultReported; /* A run of faults is reported once; a verdict re-arms it. */
};

void SolidSyslogZephyrHmacSha256Policy_Initialise(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogZephyrHmacSha256PolicyConfig* config
);
void SolidSyslogZephyrHmacSha256Policy_Cleanup(struct SolidSyslogSecurityPolicy* base);

static inline void ZephyrHmacSha256Policy_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogHmacSha256PolicyErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrHmacSha256PolicyErrorSource, category, (int32_t) code);
}

static inline void ZephyrHmacSha256Policy_ReportStatus(
    uint16_t category,
    enum SolidSyslogHmacSha256PolicyErrors code,
    int32_t status
)
{
    SolidSyslog_ErrorWithNativeCode(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrHmacSha256PolicyErrorSource,
        category,
        (int32_t) code,
        status
    );
}

#endif /* SOLIDSYSLOGZEPHYRHMACSHA256POLICYPRIVATE_H */
