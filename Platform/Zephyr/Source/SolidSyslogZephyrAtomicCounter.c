/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrAtomicCounter.h"

#include <stdint.h>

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

void SolidSyslogZephyrAtomicCounter_Initialise(struct SolidSyslogAtomicCounter* base)
{
    base->Increment = ZephyrAtomicCounter_Increment;
}

void SolidSyslogZephyrAtomicCounter_Cleanup(struct SolidSyslogAtomicCounter* base)
{
    /* Overwrite the abstract base with the shared NullAtomicCounter vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullAtomicCounter_Get();
}

static uint32_t ZephyrAtomicCounter_Increment(struct SolidSyslogAtomicCounter* base)
{
    (void) base;
    return 1U;
}
