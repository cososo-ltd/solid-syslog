/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogChannel.h"

#include <stddef.h>

#include "SolidSyslog.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogRequest.h"

void SolidSyslogChannel_Log(struct SolidSyslogChannel* channel, const struct SolidSyslogMessage* message)
{
    struct SolidSyslogRequest request = {
        .Facility = message->Facility,
        .Severity = message->Severity,
    };

    channel->Submit(channel, &request);
}
