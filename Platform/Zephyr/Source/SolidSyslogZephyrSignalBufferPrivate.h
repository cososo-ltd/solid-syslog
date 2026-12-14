/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRSIGNALBUFFERPRIVATE_H
#define SOLIDSYSLOGZEPHYRSIGNALBUFFERPRIVATE_H

#include <stdint.h>

#include <zephyr/kernel.h>

#include "SolidSyslogBufferDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrSignalBufferErrors.h"

struct SolidSyslogZephyrSignalBuffer
{
    struct SolidSyslogBuffer Base;
    struct SolidSyslogBuffer* Inner;
    struct k_sem* Signal;
};

void SolidSyslogZephyrSignalBuffer_Initialise(
    struct SolidSyslogZephyrSignalBuffer* self,
    struct SolidSyslogBuffer* inner,
    struct k_sem* signal
);
void SolidSyslogZephyrSignalBuffer_Cleanup(struct SolidSyslogBuffer* base);

static inline void ZephyrSignalBuffer_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogZephyrSignalBufferErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrSignalBufferErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRSIGNALBUFFERPRIVATE_H */
