/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The Channel vtable (Submit) and the identity a channel carries - the
 *  contract an implementor fills in (the Channel extension point). */
#ifndef SOLIDSYSLOGCHANNELDEFINITION_H
#define SOLIDSYSLOGCHANNELDEFINITION_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogHeaderFieldFunction.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogRequest;

    /** Extension point for carrying an event from code that is isolated from
     *  the logger to the side that holds it. SolidSyslogChannel_Log builds the
     *  request on the caller's side and hands it to Submit; the implementor
     *  takes it across, and on the system side passes it to
     *  SolidSyslog_LogRequest. The caller's side reads this struct and
     *  nothing else of the library's, so an implementor places it where the
     *  isolated caller can read it. */
    struct SolidSyslogChannel
    {
        /** Carry @p request to the system side. Its texts are the caller's
         *  and are valid only until Submit returns. */
        void (*Submit)(struct SolidSyslogChannel* base, const struct SolidSyslogRequest* request);
        SolidSyslogHeaderFieldFunction
            GetAppName; /**< Writes the caller's APP-NAME, on the caller's side, for each event. NULL gives NILVALUE. */
        void* GetAppNameContext; /**< Passed to GetAppName unchanged. */
        SolidSyslogHeaderFieldFunction
            GetProcessId; /**< Writes the caller's PROCID, on the caller's side, for each event. NULL gives NILVALUE. */
        void* GetProcessIdContext; /**< Passed to GetProcessId unchanged. */
    };

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGCHANNELDEFINITION_H */
