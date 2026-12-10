/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogMessageFormatter.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslog.h"
#include "SolidSyslogFormatter.h"
#include "SolidSyslogHeaderFieldFunction.h"
#include "SolidSyslogHeaderFieldPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogSdElementPrivate.h"
#include "SolidSyslogStructuredData.h"
#include "SolidSyslogTimestamp.h"
#include "SolidSyslogTimestampFormatter.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogFormatter;

enum
{
    SOLIDSYSLOG_MAX_APP_NAME_SIZE = 49,
    SOLIDSYSLOG_MAX_HOSTNAME_SIZE = 256,
    SOLIDSYSLOG_MAX_MSGID_SIZE = 33,
    SOLIDSYSLOG_MAX_PROCESS_ID_SIZE = 129
};

enum
{
    MESSAGEFORMATTER_BOM_LENGTH = 3
};

static inline void MessageFormatter_FormatUpToHostname(
    struct SolidSyslogFormatter* formatter,
    uint8_t prival,
    const struct SolidSyslogMessageFormatterContext* context
);
static inline void MessageFormatter_FormatPrival(struct SolidSyslogFormatter* formatter, uint8_t prival);
static inline uint8_t MessageFormatter_MakePrival(
    enum SolidSyslogFacility requestedFacility,
    enum SolidSyslogSeverity requestedSeverity
);
static inline uint8_t MessageFormatter_CombineFacilityAndSeverity(uint8_t facility, uint8_t severity);
static inline bool MessageFormatter_PrivalComponentsAreValid(uint8_t facility, uint8_t severity);
static inline bool MessageFormatter_FacilityIsValid(uint8_t facility);
static inline bool MessageFormatter_SeverityIsValid(uint8_t severity);
static inline void MessageFormatter_FormatTimestamp(
    struct SolidSyslogFormatter* formatter,
    SolidSyslogClockFunction clock
);
static inline void MessageFormatter_FormatStringField(
    struct SolidSyslogFormatter* formatter,
    SolidSyslogHeaderFieldFunction fn,
    void* context,
    size_t maxSize
);
static inline void MessageFormatter_FormatMsgId(struct SolidSyslogFormatter* formatter, const char* messageId);
static inline void MessageFormatter_FormatTextField(
    struct SolidSyslogFormatter* formatter,
    const struct SolidSyslogRequestText* text,
    size_t maxSize
);
static inline bool MessageFormatter_TextIsPresent(const struct SolidSyslogRequestText* text);
static inline void MessageFormatter_FormatRequestMsg(
    struct SolidSyslogFormatter* formatter,
    const struct SolidSyslogRequestText* msg
);
static inline struct SolidSyslogRequestText MessageFormatter_SkipLeadingBomInText(
    const struct SolidSyslogRequestText* msg
);
static inline bool MessageFormatter_TextStartsWithBom(const struct SolidSyslogRequestText* text);
static inline bool MessageFormatter_TextHasContent(const struct SolidSyslogRequestText* text);
static inline void MessageFormatter_FormatRequestStructuredData(
    struct SolidSyslogFormatter* formatter,
    struct SolidSyslogStructuredData** baseSd,
    size_t baseSdCount,
    const struct SolidSyslogRequestText* requestSd
);
static inline bool MessageFormatter_StringIsValid(const char* value);
static inline void MessageFormatter_FormatStructuredData(
    struct SolidSyslogFormatter* formatter,
    struct SolidSyslogStructuredData** baseSd,
    size_t baseSdCount,
    struct SolidSyslogStructuredData** messageSd,
    size_t messageSdCount
);
static inline void MessageFormatter_FormatSdElements(
    struct SolidSyslogSdElement* element,
    struct SolidSyslogStructuredData** sd,
    size_t sdCount
);
static inline void MessageFormatter_FormatMsg(struct SolidSyslogFormatter* formatter, const char* msg);
static inline const char* MessageFormatter_SkipLeadingBom(const char* msg);

void SolidSyslogMessageFormatter_Format(
    struct SolidSyslogFormatter* formatter,
    const struct SolidSyslogMessage* message,
    const struct SolidSyslogMessageFormatterContext* context,
    struct SolidSyslogStructuredData** messageSd,
    size_t messageSdCount
)
{
    MessageFormatter_FormatUpToHostname(
        formatter,
        MessageFormatter_MakePrival(message->Facility, message->Severity),
        context
    );
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatStringField(
        formatter,
        context->GetAppName,
        context->GetAppNameContext,
        SOLIDSYSLOG_MAX_APP_NAME_SIZE
    );
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatStringField(
        formatter,
        context->GetProcessId,
        context->GetProcessIdContext,
        SOLIDSYSLOG_MAX_PROCESS_ID_SIZE
    );
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatMsgId(formatter, message->MessageId);
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatStructuredData(formatter, context->Sd, context->SdCount, messageSd, messageSdCount);
    MessageFormatter_FormatMsg(formatter, message->Msg);
}

/* <PRIVAL>1 TIMESTAMP HOSTNAME: the part of the header that is the logger's
 * whoever the event came from. */
static inline void MessageFormatter_FormatUpToHostname(
    struct SolidSyslogFormatter* formatter,
    uint8_t prival,
    const struct SolidSyslogMessageFormatterContext* context
)
{
    MessageFormatter_FormatPrival(formatter, prival);
    SolidSyslogFormatter_AsciiCharacter(formatter, '1');
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatTimestamp(formatter, context->Clock);
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatStringField(
        formatter,
        context->GetHostname,
        context->GetHostnameContext,
        SOLIDSYSLOG_MAX_HOSTNAME_SIZE
    );
}

static inline void MessageFormatter_FormatPrival(struct SolidSyslogFormatter* formatter, uint8_t prival)
{
    SolidSyslogFormatter_AsciiCharacter(formatter, '<');
    SolidSyslogFormatter_Uint32(formatter, prival);
    SolidSyslogFormatter_AsciiCharacter(formatter, '>');
}

static inline uint8_t MessageFormatter_MakePrival(
    enum SolidSyslogFacility requestedFacility,
    enum SolidSyslogSeverity requestedSeverity
)
{
    uint8_t facility = (uint8_t) requestedFacility;
    uint8_t severity = (uint8_t) requestedSeverity;
    uint8_t prival =
        MessageFormatter_CombineFacilityAndSeverity(SOLIDSYSLOG_FACILITY_SYSLOG, SOLIDSYSLOG_SEVERITY_ERROR);

    if (MessageFormatter_PrivalComponentsAreValid(facility, severity))
    {
        prival = MessageFormatter_CombineFacilityAndSeverity(facility, severity);
    }

    return prival;
}

static inline uint8_t MessageFormatter_CombineFacilityAndSeverity(uint8_t facility, uint8_t severity)
{
    return (uint8_t) ((facility * UINT8_C(8)) + severity);
}

static inline bool MessageFormatter_PrivalComponentsAreValid(uint8_t facility, uint8_t severity)
{
    return MessageFormatter_FacilityIsValid(facility) && MessageFormatter_SeverityIsValid(severity);
}

static inline bool MessageFormatter_FacilityIsValid(uint8_t facility)
{
    return facility <= (uint8_t) SOLIDSYSLOG_FACILITY_LOCAL7;
}

static inline bool MessageFormatter_SeverityIsValid(uint8_t severity)
{
    return severity <= (uint8_t) SOLIDSYSLOG_SEVERITY_DEBUG;
}

static inline void MessageFormatter_FormatTimestamp(
    struct SolidSyslogFormatter* formatter,
    SolidSyslogClockFunction clock
)
{
    struct SolidSyslogTimestamp ts = {0};

    clock(&ts);
    SolidSyslogTimestampFormatter_Format(formatter, &ts);
}

static inline void MessageFormatter_FormatStringField(
    struct SolidSyslogFormatter* formatter,
    SolidSyslogHeaderFieldFunction fn,
    void* context,
    size_t maxSize
)
{
    size_t lengthBefore = SolidSyslogFormatter_Length(formatter);
    struct SolidSyslogHeaderField field;

    /* maxSize is the field's storage size (carries a NUL slot); the usable
     * field width is one less - matching the RFC HOSTNAME / APP-NAME / PROCID
     * caps the scratch-field formatter enforced before this writer existed. */
    SolidSyslogHeaderField_FromFormatter(&field, formatter, maxSize - 1U);
    fn(&field, context);

    if (SolidSyslogFormatter_Length(formatter) == lengthBefore)
    {
        SolidSyslogFormatter_NilValue(formatter);
    }
}

static inline void MessageFormatter_FormatMsgId(struct SolidSyslogFormatter* formatter, const char* messageId)
{
    size_t lengthBefore = SolidSyslogFormatter_Length(formatter);

    if (MessageFormatter_StringIsValid(messageId))
    {
        SolidSyslogFormatter_PrintUsAsciiString(formatter, messageId, SOLIDSYSLOG_MAX_MSGID_SIZE - 1);
    }

    if (SolidSyslogFormatter_Length(formatter) == lengthBefore)
    {
        SolidSyslogFormatter_NilValue(formatter);
    }
}

static inline bool MessageFormatter_StringIsValid(const char* value)
{
    return (value != NULL) && (value[0] != '\0');
}

static inline void MessageFormatter_FormatStructuredData(
    struct SolidSyslogFormatter* formatter,
    struct SolidSyslogStructuredData** baseSd,
    size_t baseSdCount,
    struct SolidSyslogStructuredData** messageSd,
    size_t messageSdCount
)
{
    size_t lengthBefore = SolidSyslogFormatter_Length(formatter);
    struct SolidSyslogSdElement element;

    SolidSyslogSdElement_FromFormatter(&element, formatter);
    MessageFormatter_FormatSdElements(&element, baseSd, baseSdCount);
    MessageFormatter_FormatSdElements(&element, messageSd, messageSdCount);

    if (SolidSyslogFormatter_Length(formatter) == lengthBefore)
    {
        SolidSyslogFormatter_NilValue(formatter);
    }
}

static inline void MessageFormatter_FormatSdElements(
    struct SolidSyslogSdElement* element,
    struct SolidSyslogStructuredData** sd,
    size_t sdCount
)
{
    for (size_t i = 0U; i < sdCount; i++)
    {
        /* Skip NULL entries rather than dereference them. Per-instance slots are
           expected to use SolidSyslogNullSd, but a per-message array is supplied
           at the call site where a conditionally-absent SD is naturally NULL -
           the library must not crash on caller input. */
        if (sd[i] != NULL)
        {
            SolidSyslogStructuredData_Format(sd[i], element);
        }
    }
}

static inline void MessageFormatter_FormatMsg(struct SolidSyslogFormatter* formatter, const char* msg)
{
    /* Guard msg before SkipLeadingBom dereferences it, then guard the
     * post-strip body so a caller-supplied BOM-only string emits no
     * dangling SP-BOM (RFC 5424 section 6.4 - the BOM belongs to a non-empty MSG). */
    if (MessageFormatter_StringIsValid(msg))
    {
        const char* body = MessageFormatter_SkipLeadingBom(msg);

        if (MessageFormatter_StringIsValid(body))
        {
            SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
            SolidSyslogFormatter_Bom(formatter);
            SolidSyslogFormatter_BoundedString(formatter, body, SOLIDSYSLOG_MAX_MESSAGE_SIZE);
        }
    }
}

/* MSG body MUST start with the UTF-8 BOM per RFC 5424 section 6.4. We always
 * emit the BOM ourselves; if the caller already prefixed one, strip it
 * so the wire frame contains exactly one. */
static inline const char* MessageFormatter_SkipLeadingBom(const char* msg)
{
    const unsigned char* bytes = (const unsigned char*) msg;
    const char* result = msg;
    if ((bytes[0] == 0xEFU) && (bytes[1] == 0xBBU) && (bytes[2] == 0xBFU))
    {
        result = &msg[3];
    }
    return result;
}

void SolidSyslogMessageFormatter_FormatRequest(
    struct SolidSyslogFormatter* formatter,
    const struct SolidSyslogRequest* request,
    const struct SolidSyslogMessageFormatterContext* context
)
{
    MessageFormatter_FormatUpToHostname(
        formatter,
        MessageFormatter_MakePrival(request->Facility, request->Severity),
        context
    );
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatTextField(formatter, &request->AppName, SOLIDSYSLOG_MAX_APP_NAME_SIZE);
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatTextField(formatter, &request->ProcessId, SOLIDSYSLOG_MAX_PROCESS_ID_SIZE);
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatTextField(formatter, &request->MessageId, SOLIDSYSLOG_MAX_MSGID_SIZE);
    SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
    MessageFormatter_FormatRequestStructuredData(formatter, context->Sd, context->SdCount, &request->Sd);
    MessageFormatter_FormatRequestMsg(formatter, &request->Msg);
}

/* maxSize carries a NUL slot, as it does for a field a callback writes. */
static inline void MessageFormatter_FormatTextField(
    struct SolidSyslogFormatter* formatter,
    const struct SolidSyslogRequestText* text,
    size_t maxSize
)
{
    size_t lengthBefore = SolidSyslogFormatter_Length(formatter);
    size_t width = maxSize - 1U;

    if (MessageFormatter_TextIsPresent(text))
    {
        SolidSyslogFormatter_PrintUsAsciiString(formatter, text->Bytes, (text->Length < width) ? text->Length : width);
    }

    if (SolidSyslogFormatter_Length(formatter) == lengthBefore)
    {
        SolidSyslogFormatter_NilValue(formatter);
    }
}

static inline bool MessageFormatter_TextIsPresent(const struct SolidSyslogRequestText* text)
{
    return (text->Bytes != NULL) && (text->Length > 0U);
}

static inline void MessageFormatter_FormatRequestStructuredData(
    struct SolidSyslogFormatter* formatter,
    struct SolidSyslogStructuredData** baseSd,
    size_t baseSdCount,
    const struct SolidSyslogRequestText* requestSd
)
{
    size_t lengthBefore = SolidSyslogFormatter_Length(formatter);
    struct SolidSyslogSdElement element;

    SolidSyslogSdElement_FromFormatter(&element, formatter);
    MessageFormatter_FormatSdElements(&element, baseSd, baseSdCount);

    if (MessageFormatter_TextIsPresent(requestSd))
    {
        SolidSyslogFormatter_BoundedBytes(formatter, requestSd->Bytes, requestSd->Length);
    }

    if (SolidSyslogFormatter_Length(formatter) == lengthBefore)
    {
        SolidSyslogFormatter_NilValue(formatter);
    }
}

static inline void MessageFormatter_FormatRequestMsg(
    struct SolidSyslogFormatter* formatter,
    const struct SolidSyslogRequestText* msg
)
{
    struct SolidSyslogRequestText body = MessageFormatter_SkipLeadingBomInText(msg);

    if (MessageFormatter_TextHasContent(&body))
    {
        SolidSyslogFormatter_AsciiCharacter(formatter, ' ');
        SolidSyslogFormatter_Bom(formatter);
        SolidSyslogFormatter_BoundedBytes(formatter, body.Bytes, body.Length);
    }
}

/* A text ends at a NUL, so one that starts with a NUL has nothing in it. */
static inline bool MessageFormatter_TextHasContent(const struct SolidSyslogRequestText* text)
{
    return MessageFormatter_TextIsPresent(text) && (text->Bytes[0] != '\0');
}

static inline struct SolidSyslogRequestText MessageFormatter_SkipLeadingBomInText(
    const struct SolidSyslogRequestText* msg
)
{
    struct SolidSyslogRequestText body = *msg;

    if (MessageFormatter_TextStartsWithBom(msg))
    {
        body.Bytes = &msg->Bytes[MESSAGEFORMATTER_BOM_LENGTH];
        body.Length = msg->Length - (size_t) MESSAGEFORMATTER_BOM_LENGTH;
    }

    return body;
}

static inline bool MessageFormatter_TextStartsWithBom(const struct SolidSyslogRequestText* text)
{
    const unsigned char* bytes = (const unsigned char*) text->Bytes;

    return (bytes != NULL) && (text->Length >= (size_t) MESSAGEFORMATTER_BOM_LENGTH) && (bytes[0] == 0xEFU) &&
           (bytes[1] == 0xBBU) && (bytes[2] == 0xBFU);
}
