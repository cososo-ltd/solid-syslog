/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRMUTEXPRIVATE_H
#define SOLIDSYSLOGZEPHYRMUTEXPRIVATE_H

#include <stdint.h>

#include <zephyr/kernel.h>

#include "SolidSyslogError.h"
#include "SolidSyslogMutexDefinition.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrMutexErrors.h"

struct SolidSyslogZephyrMutex
{
    struct SolidSyslogMutex Base;
    struct k_mutex Mutex;
};

void SolidSyslogZephyrMutex_Initialise(struct SolidSyslogMutex* base);
void SolidSyslogZephyrMutex_Cleanup(struct SolidSyslogMutex* base);

static inline void ZephyrMutex_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogMutexErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrMutexErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRMUTEXPRIVATE_H */
