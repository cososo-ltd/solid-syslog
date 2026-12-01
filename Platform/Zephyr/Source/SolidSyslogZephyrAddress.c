/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <string.h>

#include "SolidSyslogError.h"
#include "SolidSyslogZephyrAddressErrors.h"
#include "SolidSyslogZephyrAddressPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrAddressErrorSource = {
    "ZephyrAddress",
    SolidSyslogAddressErrors_Name
};

struct SolidSyslogAddress;

void SolidSyslogZephyrAddress_Initialise(struct SolidSyslogAddress* base)
{
    struct SolidSyslogZephyrAddress* self = (struct SolidSyslogZephyrAddress*) base;
    (void) memset(&self->Sockaddr, 0, sizeof(self->Sockaddr));
}

void SolidSyslogZephyrAddress_Cleanup(struct SolidSyslogAddress* base)
{
    (void) base;
}
