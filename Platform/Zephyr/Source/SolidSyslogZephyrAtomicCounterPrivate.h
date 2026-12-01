/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRATOMICCOUNTERPRIVATE_H
#define SOLIDSYSLOGZEPHYRATOMICCOUNTERPRIVATE_H

#include <stdint.h>

#include <zephyr/sys/atomic.h>

#include "SolidSyslogAtomicCounterDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrAtomicCounterErrors.h"

struct SolidSyslogZephyrAtomicCounter
{
    struct SolidSyslogAtomicCounter Base;
    atomic_t Value;
};

void SolidSyslogZephyrAtomicCounter_Initialise(struct SolidSyslogAtomicCounter* base);
void SolidSyslogZephyrAtomicCounter_Cleanup(struct SolidSyslogAtomicCounter* base);

static inline void ZephyrAtomicCounter_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogAtomicCounterErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrAtomicCounterErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRATOMICCOUNTERPRIVATE_H */
