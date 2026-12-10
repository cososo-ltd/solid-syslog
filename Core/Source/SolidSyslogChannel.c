/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogChannel.h"

#include <stddef.h>

#include "SolidSyslog.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogMessageFormatter.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogTunables.h"

static inline struct SolidSyslogRequestText Channel_TextOf(const char* string, size_t maxLength);

void SolidSyslogChannel_Log(struct SolidSyslogChannel* channel, const struct SolidSyslogMessage* message)
{
    struct SolidSyslogRequest request = {
        .Facility = message->Facility,
        .Severity = message->Severity,
        .MessageId = Channel_TextOf(message->MessageId, (size_t) SOLIDSYSLOG_MAX_MSGID_SIZE - 1U),
        .Msg = Channel_TextOf(message->Msg, SOLIDSYSLOG_MAX_MESSAGE_SIZE + (size_t) SOLIDSYSLOG_BOM_SIZE),
    };

    channel->Submit(channel, &request);
}

/* Measured no further than maxLength: the record can use no more of it. */
static inline struct SolidSyslogRequestText Channel_TextOf(const char* string, size_t maxLength)
{
    struct SolidSyslogRequestText text = {string, 0U};

    if (string != NULL)
    {
        while ((text.Length < maxLength) && (string[text.Length] != '\0'))
        {
            text.Length++;
        }
    }

    return text;
}
