/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrAesGcmPolicy.h"

#include <stdbool.h>

#include "SolidSyslogError.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogZephyrAesGcmPolicyErrors.h"
#include "SolidSyslogZephyrAesGcmPolicyPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrAesGcmPolicyErrorSource = {
    "ZephyrAesGcmPolicy",
    SolidSyslogAesGcmPolicyErrors_Name
};

static inline struct SolidSyslogZephyrAesGcmPolicy* ZephyrAesGcmPolicy_SelfFromBase(
    struct SolidSyslogSecurityPolicy* base
);

void SolidSyslogZephyrAesGcmPolicy_Initialise(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogZephyrAesGcmPolicyConfig* config
)
{
    struct SolidSyslogZephyrAesGcmPolicy* self = ZephyrAesGcmPolicy_SelfFromBase(base);
    self->Base.TrailerSize = 28;
    self->Config = *config;
    self->FaultReported = false;
}

void SolidSyslogZephyrAesGcmPolicy_Cleanup(struct SolidSyslogSecurityPolicy* base)
{
    (void) base;
}

static inline struct SolidSyslogZephyrAesGcmPolicy* ZephyrAesGcmPolicy_SelfFromBase(
    struct SolidSyslogSecurityPolicy* base
)
{
    /* Base is the first member of the instance struct - see Private.h. */
    return (struct SolidSyslogZephyrAesGcmPolicy*) base;
}
