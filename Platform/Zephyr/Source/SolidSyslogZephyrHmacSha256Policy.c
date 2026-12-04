/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrHmacSha256Policy.h"

#include <stdbool.h>

#include "SolidSyslogError.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogZephyrHmacSha256PolicyErrors.h"
#include "SolidSyslogZephyrHmacSha256PolicyPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrHmacSha256PolicyErrorSource = {
    "ZephyrHmacSha256Policy",
    SolidSyslogHmacSha256PolicyErrors_Name
};

static inline struct SolidSyslogZephyrHmacSha256Policy* ZephyrHmacSha256Policy_SelfFromBase(
    struct SolidSyslogSecurityPolicy* base
);

void SolidSyslogZephyrHmacSha256Policy_Initialise(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogZephyrHmacSha256PolicyConfig* config
)
{
    struct SolidSyslogZephyrHmacSha256Policy* self = ZephyrHmacSha256Policy_SelfFromBase(base);
    self->Base.TrailerSize = 32;
    self->Config = *config;
    self->FaultReported = false;
}

void SolidSyslogZephyrHmacSha256Policy_Cleanup(struct SolidSyslogSecurityPolicy* base)
{
    (void) base;
}

static inline struct SolidSyslogZephyrHmacSha256Policy* ZephyrHmacSha256Policy_SelfFromBase(
    struct SolidSyslogSecurityPolicy* base
)
{
    /* Base is the first member of the instance struct - see Private.h. */
    return (struct SolidSyslogZephyrHmacSha256Policy*) base;
}
