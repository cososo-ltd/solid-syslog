/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogChannel.h"

#include <stddef.h>

#include "SolidSyslog.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogFormatter.h"
#include "SolidSyslogHeaderFieldFunction.h"
#include "SolidSyslogHeaderFieldPrivate.h"
#include "SolidSyslogMessageFormatter.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogTunables.h"

static inline struct SolidSyslogRequestText Channel_TextOf(const char* string, size_t maxLength);
static inline struct SolidSyslogRequestText Channel_FormatField(
    SolidSyslogFormatterStorage* storage,
    size_t maxSize,
    SolidSyslogHeaderFieldFunction fn,
    void* context
);

void SolidSyslogChannel_Log(struct SolidSyslogChannel* channel, const struct SolidSyslogMessage* message)
{
    if ((channel != NULL) && (message != NULL))
    {
        SolidSyslogFormatterStorage appName[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_APP_NAME_SIZE)];
        SolidSyslogFormatterStorage processId[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_PROCESS_ID_SIZE)];
        struct SolidSyslogRequest request = {
            .Facility = message->Facility,
            .Severity = message->Severity,
            .MessageId = Channel_TextOf(message->MessageId, (size_t) SOLIDSYSLOG_MAX_MSGID_SIZE - 1U),
            .Msg = Channel_TextOf(message->Msg, SOLIDSYSLOG_MAX_MESSAGE_SIZE + (size_t) SOLIDSYSLOG_BOM_SIZE),
            .AppName =
                Channel_FormatField(appName, SOLIDSYSLOG_MAX_APP_NAME_SIZE, channel->GetAppName, channel->GetAppNameContext),
            .ProcessId = Channel_FormatField(
                processId,
                SOLIDSYSLOG_MAX_PROCESS_ID_SIZE,
                channel->GetProcessId,
                channel->GetProcessIdContext
            ),
        };

        channel->Submit(channel, &request);
    }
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

/* The callback writes into the caller's own storage, through the sink that
 * owns the field's charset and width; what it wrote crosses as text. */
static inline struct SolidSyslogRequestText Channel_FormatField(
    SolidSyslogFormatterStorage* storage,
    size_t maxSize,
    SolidSyslogHeaderFieldFunction fn,
    void* context
)
{
    struct SolidSyslogFormatter* formatter = SolidSyslogFormatter_Create(storage, maxSize);
    struct SolidSyslogHeaderField field;

    SolidSyslogHeaderField_FromFormatter(&field, formatter, maxSize - 1U);

    /* An absent callback writes nothing, and the logger gives NILVALUE. */
    if (fn != NULL)
    {
        fn(&field, context);
    }

    struct SolidSyslogRequestText text = {
        SolidSyslogFormatter_AsFormattedBuffer(formatter),
        SolidSyslogFormatter_Length(formatter),
    };

    return text;
}
