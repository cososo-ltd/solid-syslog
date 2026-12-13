/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  One event as it crosses from an isolated caller to the logger
 *  (SolidSyslogRequest), and SolidSyslog_LogRequest, which the system side of
 *  a Channel calls with it. For Channel implementors; application code logs
 *  through SolidSyslogChannel.h and never builds a request. */
#ifndef SOLIDSYSLOGREQUEST_H
#define SOLIDSYSLOGREQUEST_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogPrival.h"

#include <stddef.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslog;

    /** Text carried by a request. It need not be NUL-terminated: the logger
     *  reads Bytes[0..Length) and nothing beyond, and stops early at a NUL.
     *  A NULL Bytes or a zero Length is an absent text. */
    struct SolidSyslogRequestText
    {
        const char* Bytes;
        size_t Length;
    };

    /** What only the caller knows about one event. The logger supplies the
     *  rest when it makes the record: TIMESTAMP, HOSTNAME and its own
     *  structured data. The texts are read during SolidSyslog_LogRequest and
     *  need not outlive it. */
    struct SolidSyslogRequest
    {
        enum SolidSyslogFacility Facility;
        enum SolidSyslogSeverity Severity;
        struct SolidSyslogRequestText MessageId; /**< RFC 5424 MSGID. */
        struct SolidSyslogRequestText Msg; /**< RFC 5424 MSG. */
        struct SolidSyslogRequestText AppName; /**< The caller's APP-NAME; absent gives NILVALUE. */
        struct SolidSyslogRequestText ProcessId; /**< The caller's PROCID; absent gives NILVALUE. */
        /** The caller's own SD-ELEMENTs, already formatted. They are written
         *  as given, after the logger's own: that they are well formed, and
         *  that no SD-ID repeats one of the logger's, is the caller's to
         *  ensure. */
        struct SolidSyslogRequestText Sd;
    };

    /** As SolidSyslog_Log, for an event that arrived as a request: the record
     *  takes its APP-NAME, PROCID, MSGID, MSG and the structured data that
     *  follows the logger's own from @p request, and the logger's GetAppName
     *  and GetProcessId are not called. Runs on the system side, where the
     *  logger is. A NULL handle or request is reported via SolidSyslog_Error
     *  and otherwise ignored. */
    void SolidSyslog_LogRequest(struct SolidSyslog * handle, const struct SolidSyslogRequest* request);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGREQUEST_H */
