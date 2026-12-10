/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogChannel.h"

#include <stddef.h>

#include "SolidSyslog.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogRequest.h"

static inline struct SolidSyslogRequestText Channel_TextOf(const char* string);

void SolidSyslogChannel_Log(struct SolidSyslogChannel* channel, const struct SolidSyslogMessage* message)
{
    struct SolidSyslogRequest request = {
        .Facility = message->Facility,
        .Severity = message->Severity,
        .MessageId = Channel_TextOf(message->MessageId),
        .Msg = Channel_TextOf(message->Msg),
    };

    channel->Submit(channel, &request);
}

static inline struct SolidSyslogRequestText Channel_TextOf(const char* string)
{
    struct SolidSyslogRequestText text = {string, 0U};

    if (string != NULL)
    {
        while (string[text.Length] != '\0')
        {
            text.Length++;
        }
    }

    return text;
}
