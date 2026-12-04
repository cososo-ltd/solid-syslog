/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRAESGCMPOLICYPRIVATE_H
#define SOLIDSYSLOGZEPHYRAESGCMPOLICYPRIVATE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAesGcmPolicy.h"
#include "SolidSyslogZephyrAesGcmPolicyErrors.h"

enum
{
    ZEPHYR_AES_GCM_POLICY_TAG_SIZE = 16,
    /* The largest body the store hands over, and its tag. */
    ZEPHYR_AES_GCM_POLICY_SCRATCH_SIZE = SOLIDSYSLOG_MAX_MESSAGE_SIZE + ZEPHYR_AES_GCM_POLICY_TAG_SIZE
};

struct SolidSyslogZephyrAesGcmPolicy
{
    struct SolidSyslogSecurityPolicy Base;
    struct SolidSyslogZephyrAesGcmPolicyConfig Config;
    bool FaultReported; /* A run of faults is reported once; a verdict re-arms it. */
    uint8_t Scratch[ZEPHYR_AES_GCM_POLICY_SCRATCH_SIZE]; /* PSA gives no leave to work in place. */
};

void SolidSyslogZephyrAesGcmPolicy_Initialise(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogZephyrAesGcmPolicyConfig* config
);
void SolidSyslogZephyrAesGcmPolicy_Cleanup(struct SolidSyslogSecurityPolicy* base);

static inline void ZephyrAesGcmPolicy_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogAesGcmPolicyErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrAesGcmPolicyErrorSource, category, (int32_t) code);
}

static inline void ZephyrAesGcmPolicy_ReportStatus(
    uint16_t category,
    enum SolidSyslogAesGcmPolicyErrors code,
    int32_t status
)
{
    SolidSyslog_ErrorWithNativeCode(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrAesGcmPolicyErrorSource,
        category,
        (int32_t) code,
        status
    );
}

#endif /* SOLIDSYSLOGZEPHYRAESGCMPOLICYPRIVATE_H */
