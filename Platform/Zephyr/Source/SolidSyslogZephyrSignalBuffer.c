/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrSignalBuffer.h"

#include <stddef.h>

#include <zephyr/kernel.h>

#include "SolidSyslogBuffer.h"
#include "SolidSyslogBufferDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogZephyrSignalBufferErrors.h"
#include "SolidSyslogZephyrSignalBufferPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrSignalBufferErrorSource = {
    "ZephyrSignalBuffer",
    SolidSyslogZephyrSignalBufferErrors_Name
};

static void ZephyrSignalBuffer_Write(struct SolidSyslogBuffer* base, const void* data, size_t size);

static inline struct SolidSyslogZephyrSignalBuffer* ZephyrSignalBuffer_SelfFromBase(struct SolidSyslogBuffer* base);

void SolidSyslogZephyrSignalBuffer_Initialise(
    struct SolidSyslogBuffer* base,
    struct SolidSyslogBuffer* inner,
    struct k_sem* signal
)
{
    struct SolidSyslogZephyrSignalBuffer* self = ZephyrSignalBuffer_SelfFromBase(base);
    self->Base.Write = ZephyrSignalBuffer_Write;
    self->Inner = inner;
    self->Signal = signal;
}

static inline struct SolidSyslogZephyrSignalBuffer* ZephyrSignalBuffer_SelfFromBase(struct SolidSyslogBuffer* base)
{
    return (struct SolidSyslogZephyrSignalBuffer*) base;
}

void SolidSyslogZephyrSignalBuffer_Cleanup(struct SolidSyslogBuffer* base)
{
    (void) base;
}

static void ZephyrSignalBuffer_Write(struct SolidSyslogBuffer* base, const void* data, size_t size)
{
    struct SolidSyslogZephyrSignalBuffer* self = ZephyrSignalBuffer_SelfFromBase(base);
    SolidSyslogBuffer_Write(self->Inner, data, size);
    k_sem_give(self->Signal);
}
