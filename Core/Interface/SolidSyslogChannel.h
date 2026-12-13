/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The logging API for code that is isolated from the logger - another
 *  privilege level or another process: SolidSyslogChannel_Log and
 *  SolidSyslogChannel_LogWithSd. */
#ifndef SOLIDSYSLOGCHANNEL_H
#define SOLIDSYSLOGCHANNEL_H

#include "SolidSyslog.h"
#include "SolidSyslogExternC.h"

#include <stddef.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogChannel;
    struct SolidSyslogStructuredData;

    /** Send @p message to the logger @p channel reaches. The record carries
     *  the channel's APP-NAME and PROCID, and the logger's TIMESTAMP,
     *  HOSTNAME and structured data. The call reads the channel and the
     *  caller's own memory and nothing else of the library's, and reports
     *  nothing: a NULL channel or message is ignored. */
    void SolidSyslogChannel_Log(struct SolidSyslogChannel * channel, const struct SolidSyslogMessage* message);

    /** As SolidSyslogChannel_Log, but also sends @p sd[0..sdCount) as the
     *  caller's own SD-ELEMENTs, which the record carries after the logger's.
     *  They are formatted to text on the caller's side, in a buffer of
     *  SOLIDSYSLOG_MAX_MESSAGE_SIZE bytes on the calling thread's stack, so
     *  the SD objects need only live for the duration of the call. A NULL
     *  entry is skipped, and a NULL @p sd sends none. */
    void SolidSyslogChannel_LogWithSd(
        struct SolidSyslogChannel * channel,
        const struct SolidSyslogMessage* message,
        struct SolidSyslogStructuredData** sd,
        size_t sdCount
    );

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGCHANNEL_H */
