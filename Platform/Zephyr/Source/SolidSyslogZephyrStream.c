/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrStream.h"

#include "SolidSyslogError.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogStreamDefinition.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogZephyrStreamErrors.h"
#include "SolidSyslogZephyrStreamPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrStreamErrorSource = {
    "ZephyrStream",
    SolidSyslogTcpStreamErrors_Name
};

void SolidSyslogZephyrStream_Initialise(
    struct SolidSyslogStream* base,
    const struct SolidSyslogZephyrStreamConfig* config
)
{
    (void) config;
    *base = *SolidSyslogNullStream_Get();
}

void SolidSyslogZephyrStream_Cleanup(struct SolidSyslogStream* base)
{
    /* Overwrite the abstract base with the shared NullStream vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullStream_Get();
}
