/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrAtomicCounter.h"

#include <stdint.h>

#include <zephyr/sys/atomic.h>

#include "SolidSyslogAtomicCounter.h"
#include "SolidSyslogAtomicCounterDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogNullAtomicCounter.h"
#include "SolidSyslogZephyrAtomicCounterErrors.h"
#include "SolidSyslogZephyrAtomicCounterPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrAtomicCounterErrorSource = {
    "ZephyrAtomicCounter",
    SolidSyslogAtomicCounterErrors_Name
};

static uint32_t ZephyrAtomicCounter_Increment(struct SolidSyslogAtomicCounter* base);

static inline struct SolidSyslogZephyrAtomicCounter* ZephyrAtomicCounter_SelfFromBase(
    struct SolidSyslogAtomicCounter* base
);

void SolidSyslogZephyrAtomicCounter_Initialise(struct SolidSyslogAtomicCounter* base)
{
    struct SolidSyslogZephyrAtomicCounter* self = ZephyrAtomicCounter_SelfFromBase(base);
    self->Base.Increment = ZephyrAtomicCounter_Increment;
    (void) atomic_set(&self->Value, 0);
}

static inline struct SolidSyslogZephyrAtomicCounter* ZephyrAtomicCounter_SelfFromBase(
    struct SolidSyslogAtomicCounter* base
)
{
    return (struct SolidSyslogZephyrAtomicCounter*) base;
}

void SolidSyslogZephyrAtomicCounter_Cleanup(struct SolidSyslogAtomicCounter* base)
{
    /* Overwrite the abstract base with the shared NullAtomicCounter vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullAtomicCounter_Get();
}

static uint32_t ZephyrAtomicCounter_Increment(struct SolidSyslogAtomicCounter* base)
{
    struct SolidSyslogZephyrAtomicCounter* self = ZephyrAtomicCounter_SelfFromBase(base);
    atomic_val_t current = 0;
    atomic_val_t next = 0;
    do
    {
        current = atomic_get(&self->Value);
        next = (current >= (atomic_val_t) SOLIDSYSLOG_SEQUENCE_ID_MAX) ? 1 : (current + 1);
    } while (!atomic_cas(&self->Value, current, next));
    return (uint32_t) next;
}
