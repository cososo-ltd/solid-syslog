/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrFsFile.h"

#include "SolidSyslogError.h"
#include "SolidSyslogFileDefinition.h"
#include "SolidSyslogFileErrors.h"
#include "SolidSyslogNullFile.h"
#include "SolidSyslogZephyrFsFilePrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrFsFileErrorSource = {"ZephyrFsFile", SolidSyslogFileErrors_Name};

void SolidSyslogZephyrFsFile_Initialise(struct SolidSyslogFile* base)
{
    /* Start from the Null vtable so any slot this adapter has not filled is a
     * safe no-op rather than a NULL dispatch. */
    *base = *SolidSyslogNullFile_Get();
}

void SolidSyslogZephyrFsFile_Cleanup(struct SolidSyslogFile* base)
{
    /* Overwrite the abstract base with the shared NullFile vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullFile_Get();
}
