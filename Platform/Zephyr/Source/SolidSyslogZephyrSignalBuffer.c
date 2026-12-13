/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrSignalBuffer.h"

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/kernel.h>

#include "SolidSyslogBuffer.h"
#include "SolidSyslogBufferDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogNullBuffer.h"
#include "SolidSyslogZephyrSignalBufferErrors.h"
#include "SolidSyslogZephyrSignalBufferPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrSignalBufferErrorSource = {
    "ZephyrSignalBuffer",
    SolidSyslogZephyrSignalBufferErrors_Name
};

static void ZephyrSignalBuffer_Write(struct SolidSyslogBuffer* base, const void* data, size_t size);
static bool ZephyrSignalBuffer_Read(struct SolidSyslogBuffer* base, void* data, size_t maxSize, size_t* bytesRead);
static bool ZephyrSignalBuffer_IsFull(struct SolidSyslogBuffer* base);

static inline struct SolidSyslogZephyrSignalBuffer* ZephyrSignalBuffer_SelfFromBase(struct SolidSyslogBuffer* base);

void SolidSyslogZephyrSignalBuffer_Initialise(
    struct SolidSyslogBuffer* base,
    struct SolidSyslogBuffer* inner,
    struct k_sem* signal
)
{
    struct SolidSyslogZephyrSignalBuffer* self = ZephyrSignalBuffer_SelfFromBase(base);
    self->Base.Write = ZephyrSignalBuffer_Write;
    self->Base.Read = ZephyrSignalBuffer_Read;
    self->Base.IsFull = ZephyrSignalBuffer_IsFull;
    self->Inner = inner;
    self->Signal = signal;
}

static inline struct SolidSyslogZephyrSignalBuffer* ZephyrSignalBuffer_SelfFromBase(struct SolidSyslogBuffer* base)
{
    return (struct SolidSyslogZephyrSignalBuffer*) base;
}

void SolidSyslogZephyrSignalBuffer_Cleanup(struct SolidSyslogBuffer* base)
{
    /* Overwrite the abstract base with the shared NullBuffer vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullBuffer_Get();
}

static void ZephyrSignalBuffer_Write(struct SolidSyslogBuffer* base, const void* data, size_t size)
{
    struct SolidSyslogZephyrSignalBuffer* self = ZephyrSignalBuffer_SelfFromBase(base);
    SolidSyslogBuffer_Write(self->Inner, data, size);
    k_sem_give(self->Signal);
}

static bool ZephyrSignalBuffer_Read(struct SolidSyslogBuffer* base, void* data, size_t maxSize, size_t* bytesRead)
{
    return SolidSyslogBuffer_Read(ZephyrSignalBuffer_SelfFromBase(base)->Inner, data, maxSize, bytesRead);
}

static bool ZephyrSignalBuffer_IsFull(struct SolidSyslogBuffer* base)
{
    return SolidSyslogBuffer_IsFull(ZephyrSignalBuffer_SelfFromBase(base)->Inner);
}
