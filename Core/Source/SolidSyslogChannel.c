/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* Everything here runs on the caller's side, which may hold none of the
 * library's memory: no statics, and no SolidSyslog_Error. */

#include "SolidSyslogChannel.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslog.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogFormatter.h"
#include "SolidSyslogHeaderFieldFunction.h"
#include "SolidSyslogHeaderFieldPrivate.h"
#include "SolidSyslogMessageFormatter.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogSdElementPrivate.h"
#include "SolidSyslogStructuredData.h"
#include "SolidSyslogTunables.h"

static inline bool Channel_CanSubmit(
    const struct SolidSyslogChannel* channel,
    const struct SolidSyslogMessage* message
);
static void Channel_Submit(
    struct SolidSyslogChannel* channel,
    const struct SolidSyslogMessage* message,
    const struct SolidSyslogRequestText* sd
);
static inline struct SolidSyslogRequestText Channel_TextOf(const char* string, size_t maxLength);
static inline struct SolidSyslogRequestText Channel_FormatField(
    SolidSyslogFormatterStorage* storage,
    size_t maxSize,
    SolidSyslogHeaderFieldFunction fn,
    void* context
);
static inline struct SolidSyslogRequestText Channel_FormattedText(struct SolidSyslogFormatter* formatter);
static inline void Channel_FormatSd(
    struct SolidSyslogFormatter* formatter,
    struct SolidSyslogStructuredData** sd,
    size_t sdCount
);

void SolidSyslogChannel_Log(struct SolidSyslogChannel* channel, const struct SolidSyslogMessage* message)
{
    if (Channel_CanSubmit(channel, message))
    {
        struct SolidSyslogRequestText noSd = {NULL, 0U};

        Channel_Submit(channel, message, &noSd);
    }
}

static inline bool Channel_CanSubmit(const struct SolidSyslogChannel* channel, const struct SolidSyslogMessage* message)
{
    return (channel != NULL) && (message != NULL);
}

static void Channel_Submit(
    struct SolidSyslogChannel* channel,
    const struct SolidSyslogMessage* message,
    const struct SolidSyslogRequestText* sd
)
{
    SolidSyslogFormatterStorage appName[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_APP_NAME_SIZE)];
    SolidSyslogFormatterStorage processId[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_PROCESS_ID_SIZE)];
    struct SolidSyslogRequest request = {
        .Facility = message->Facility,
        .Severity = message->Severity,
        .MessageId = Channel_TextOf(message->MessageId, (size_t) SOLIDSYSLOG_MAX_MSGID_SIZE - 1U),
        .Msg = Channel_TextOf(message->Msg, SOLIDSYSLOG_MAX_MESSAGE_SIZE + (size_t) SOLIDSYSLOG_BOM_SIZE),
        .AppName = Channel_FormatField(
            appName,
            SOLIDSYSLOG_MAX_APP_NAME_SIZE,
            channel->GetAppName,
            channel->GetAppNameContext
        ),
        .ProcessId = Channel_FormatField(
            processId,
            SOLIDSYSLOG_MAX_PROCESS_ID_SIZE,
            channel->GetProcessId,
            channel->GetProcessIdContext
        ),
        .Sd = *sd,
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

    return Channel_FormattedText(formatter);
}

static inline struct SolidSyslogRequestText Channel_FormattedText(struct SolidSyslogFormatter* formatter)
{
    struct SolidSyslogRequestText text = {
        SolidSyslogFormatter_AsFormattedBuffer(formatter),
        SolidSyslogFormatter_Length(formatter),
    };

    return text;
}

void SolidSyslogChannel_LogWithSd(
    struct SolidSyslogChannel* channel,
    const struct SolidSyslogMessage* message,
    struct SolidSyslogStructuredData** sd,
    size_t sdCount
)
{
    if (Channel_CanSubmit(channel, message))
    {
        SolidSyslogFormatterStorage storage[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_MESSAGE_SIZE)];
        struct SolidSyslogFormatter* formatter = SolidSyslogFormatter_Create(storage, SOLIDSYSLOG_MAX_MESSAGE_SIZE);

        Channel_FormatSd(formatter, sd, sdCount);

        struct SolidSyslogRequestText sdText = Channel_FormattedText(formatter);

        Channel_Submit(channel, message, &sdText);
    }
}

static inline void Channel_FormatSd(
    struct SolidSyslogFormatter* formatter,
    struct SolidSyslogStructuredData** sd,
    size_t sdCount
)
{
    struct SolidSyslogSdElement element;

    SolidSyslogSdElement_FromFormatter(&element, formatter);

    /* A count with no array behind it sends none: the caller's side has no
     * error handler to report the pairing to. */
    size_t safeSdCount = (sd != NULL) ? sdCount : 0U;

    for (size_t i = 0U; i < safeSdCount; i++)
    {
        /* A per-message array is built at the call site, where an absent
         * SD is naturally NULL. */
        if (sd[i] != NULL)
        {
            SolidSyslogStructuredData_Format(sd[i], &element);
        }
    }
}
