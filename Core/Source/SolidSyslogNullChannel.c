/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogNullChannel.h"

#include <stddef.h>

#include "SolidSyslogChannelDefinition.h"

struct SolidSyslogRequest;

static void NullChannel_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request);

struct SolidSyslogChannel* SolidSyslogNullChannel_Get(void)
{
    static struct SolidSyslogChannel instance = {
        .Submit = NullChannel_Submit,
        .GetAppName = NULL,
        .GetAppNameContext = NULL,
        .GetProcessId = NULL,
        .GetProcessIdContext = NULL,
    };
    return &instance;
}

static void NullChannel_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request)
{
    (void) base;
    (void) request;
}
