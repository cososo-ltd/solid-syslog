/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrChannel.h"

#include <stddef.h>

#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogNullChannel.h"
#include "SolidSyslogZephyrChannelErrors.h"
#include "SolidSyslogZephyrChannelPrivate.h"
#include "SolidSyslogZephyrChannelSyscall.h"

struct SolidSyslogRequest;

const struct SolidSyslogErrorSource SolidSyslogZephyrChannelErrorSource = {
    "ZephyrChannel",
    SolidSyslogChannelErrors_Name
};

static void ZephyrChannel_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request);

static inline struct SolidSyslogZephyrChannel* ZephyrChannel_SelfFromBase(struct SolidSyslogChannel* base);

void SolidSyslogZephyrChannel_Initialise(
    struct SolidSyslogZephyrChannel* self,
    size_t index,
    const struct SolidSyslogZephyrChannelConfig* config
)
{
    self->Base.Submit = ZephyrChannel_Submit;
    self->Base.GetAppName = config->GetAppName;
    self->Base.GetAppNameContext = config->GetAppNameContext;
    self->Base.GetProcessId = config->GetProcessId;
    self->Base.GetProcessIdContext = config->GetProcessIdContext;
    self->Index = index;
}

void SolidSyslogZephyrChannel_Cleanup(struct SolidSyslogChannel* base)
{
    /* The Null channel's content, so a call through a destroyed handle is
     * carried nowhere. */
    *base = *SolidSyslogNullChannel_Get();
}

/* Runs in the calling thread's own mode. */
static void ZephyrChannel_Submit(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request)
{
    SolidSyslogZephyrChannel_SubmitRequest(ZephyrChannel_SelfFromBase(base)->Index, request);
}

static inline struct SolidSyslogZephyrChannel* ZephyrChannel_SelfFromBase(struct SolidSyslogChannel* base)
{
    return (struct SolidSyslogZephyrChannel*) base;
}
