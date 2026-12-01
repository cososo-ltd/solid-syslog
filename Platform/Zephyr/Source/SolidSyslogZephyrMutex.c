/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrMutex.h"

#include <zephyr/kernel.h>

#include "SolidSyslogError.h"
#include "SolidSyslogMutexDefinition.h"
#include "SolidSyslogNullMutex.h"
#include "SolidSyslogZephyrMutexErrors.h"
#include "SolidSyslogZephyrMutexPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrMutexErrorSource = {"ZephyrMutex", SolidSyslogMutexErrors_Name};

static void ZephyrMutex_Lock(struct SolidSyslogMutex* base);
static void ZephyrMutex_Unlock(struct SolidSyslogMutex* base);

static inline struct SolidSyslogZephyrMutex* ZephyrMutex_SelfFromBase(struct SolidSyslogMutex* base);

void SolidSyslogZephyrMutex_Initialise(struct SolidSyslogMutex* base)
{
    struct SolidSyslogZephyrMutex* self = ZephyrMutex_SelfFromBase(base);
    (void) k_mutex_init(&self->Mutex);
    self->Base.Lock = ZephyrMutex_Lock;
    self->Base.Unlock = ZephyrMutex_Unlock;
}

static inline struct SolidSyslogZephyrMutex* ZephyrMutex_SelfFromBase(struct SolidSyslogMutex* base)
{
    return (struct SolidSyslogZephyrMutex*) base;
}

/* Nothing goes back to the kernel: Zephyr has no call that deletes a mutex. */
void SolidSyslogZephyrMutex_Cleanup(struct SolidSyslogMutex* base)
{
    /* Overwrite the abstract base with the shared NullMutex vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullMutex_Get();
}

static void ZephyrMutex_Lock(struct SolidSyslogMutex* base)
{
    (void) k_mutex_lock(&ZephyrMutex_SelfFromBase(base)->Mutex, K_FOREVER);
}

static void ZephyrMutex_Unlock(struct SolidSyslogMutex* base)
{
    (void) k_mutex_unlock(&ZephyrMutex_SelfFromBase(base)->Mutex);
}
