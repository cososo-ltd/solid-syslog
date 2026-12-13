/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrSignalBuffer.h"

#include "SolidSyslogBufferDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogZephyrSignalBufferErrors.h"
#include "SolidSyslogZephyrSignalBufferPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrSignalBufferErrorSource = {
    "ZephyrSignalBuffer",
    SolidSyslogZephyrSignalBufferErrors_Name
};

void SolidSyslogZephyrSignalBuffer_Initialise(
    struct SolidSyslogBuffer* base,
    struct SolidSyslogBuffer* inner,
    struct k_sem* signal
)
{
    (void) base;
    (void) inner;
    (void) signal;
}

void SolidSyslogZephyrSignalBuffer_Cleanup(struct SolidSyslogBuffer* base)
{
    (void) base;
}
