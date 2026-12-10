/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGMESSAGEFORMATTER_H
#define SOLIDSYSLOGMESSAGEFORMATTER_H

#include "SolidSyslogExternC.h"

#include <stddef.h>

#include "SolidSyslogHeaderFieldFunction.h"
#include "SolidSyslogTimestamp.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Storage sizes of the header fields: each carries a NUL slot, so the
     * usable width is one less. */
    enum
    {
        SOLIDSYSLOG_MAX_APP_NAME_SIZE = 49,
        SOLIDSYSLOG_MAX_HOSTNAME_SIZE = 256,
        SOLIDSYSLOG_MAX_MSGID_SIZE = 33,
        SOLIDSYSLOG_MAX_PROCESS_ID_SIZE = 129
    };

    /* The UTF-8 byte order mark that opens MSG. */
    enum
    {
        SOLIDSYSLOG_BOM_SIZE = 3
    };

    struct SolidSyslogFormatter;
    struct SolidSyslogMessage;
    struct SolidSyslogRequest;
    struct SolidSyslogStructuredData;

    /* The per-instance inputs the message formatter reads while building an
     * RFC 5424 frame. Owned by struct SolidSyslog as its single copy; the
     * install/reset sites write through it. */
    struct SolidSyslogMessageFormatterContext
    {
        SolidSyslogClockFunction Clock;
        SolidSyslogHeaderFieldFunction GetHostname;
        void* GetHostnameContext;
        SolidSyslogHeaderFieldFunction GetAppName;
        void* GetAppNameContext;
        SolidSyslogHeaderFieldFunction GetProcessId;
        void* GetProcessIdContext;
        struct SolidSyslogStructuredData** Sd;
        size_t SdCount;
    };

    /* Emits a full RFC 5424 SYSLOG-MSG into f:
     * <PRIVAL>1 TIMESTAMP HOSTNAME APP-NAME PROCID MSGID SD [SP BOM MSG].
     * Captures the timestamp via context->Clock and delegates its formatting
     * to SolidSyslogTimestampFormatter_Format. The SD area emits the per-instance
     * SDs (context->Sd) followed by the per-message SDs (messageSd[0..messageSdCount)),
     * NILVALUE only when neither produces an element. */
    void SolidSyslogMessageFormatter_Format(
        struct SolidSyslogFormatter * formatter,
        const struct SolidSyslogMessage* message,
        const struct SolidSyslogMessageFormatterContext* context,
        struct SolidSyslogStructuredData** messageSd,
        size_t messageSdCount
    );

    /* As SolidSyslogMessageFormatter_Format, for an event that arrived as a
     * request: APP-NAME, PROCID and the SD that follows the per-instance SDs
     * are the request's, and context's GetAppName and GetProcessId are not
     * called. No byte outside a request text's stated length is read. */
    void SolidSyslogMessageFormatter_FormatRequest(
        struct SolidSyslogFormatter * formatter,
        const struct SolidSyslogRequest* request,
        const struct SolidSyslogMessageFormatterContext* context
    );

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGMESSAGEFORMATTER_H */
