/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogStreamOpenHealth.h"

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogMacros.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogTlsCredentialsErrors.h"
#include "SolidSyslogTlsStreamErrors.h"

enum
{
    STREAM_OPEN_HEALTH_DETAILS_HELD = 32 /* One bit each in Reported. */
};

/* Every detail reported through here is one the run can hold. */
SOLIDSYSLOG_STATIC_ASSERT(
    (int32_t) SOLIDSYSLOG_TCP_STREAM_ERROR_MAX <= (int32_t) STREAM_OPEN_HEALTH_DETAILS_HELD,
    A run must hold every TCP stream detail
);
SOLIDSYSLOG_STATIC_ASSERT(
    (int32_t) SOLIDSYSLOG_TLS_STREAM_ERROR_MAX <= (int32_t) STREAM_OPEN_HEALTH_DETAILS_HELD,
    A run must hold every TLS stream detail
);
SOLIDSYSLOG_STATIC_ASSERT(
    (int32_t) SOLIDSYSLOG_TLS_CREDENTIALS_ERROR_MAX <= (int32_t) STREAM_OPEN_HEALTH_DETAILS_HELD,
    A run must hold every TLS credentials detail
);

static inline bool StreamOpenHealth_Admit(struct SolidSyslogStreamOpenHealth* self, int32_t detail);
static inline bool StreamOpenHealth_CanHold(int32_t detail);

void SolidSyslogStreamOpenHealth_ReportFailure(
    struct SolidSyslogStreamOpenHealth* self,
    const struct SolidSyslogErrorSource* source,
    enum SolidSyslogSeverity severity,
    uint16_t category,
    int32_t detail
)
{
    if (StreamOpenHealth_Admit(self, detail))
    {
        SolidSyslog_Error(severity, source, category, detail);
    }
}

/* Whether this failure is news, recording it when it is. A detail is news
 * the first time in a run; the native code behind it may vary (a different
 * errno for the same refusal) without being news. A detail the run cannot
 * hold is news every time, so that none is ever hidden. */
static inline bool StreamOpenHealth_Admit(struct SolidSyslogStreamOpenHealth* self, int32_t detail)
{
    bool isNews = true;
    if (StreamOpenHealth_CanHold(detail))
    {
        uint32_t mark = (uint32_t) 1U << (uint32_t) detail;
        isNews = (self->Reported & mark) == 0U;
        self->Reported |= mark;
    }
    return isNews;
}

static inline bool StreamOpenHealth_CanHold(int32_t detail)
{
    return (detail >= 0) && (detail < (int32_t) STREAM_OPEN_HEALTH_DETAILS_HELD);
}

void SolidSyslogStreamOpenHealth_ReportFailureWithNativeCode(
    struct SolidSyslogStreamOpenHealth* self,
    const struct SolidSyslogErrorSource* source,
    enum SolidSyslogSeverity severity,
    uint16_t category,
    int32_t detail,
    int32_t nativeCode
)
{
    if (StreamOpenHealth_Admit(self, detail))
    {
        SolidSyslog_ErrorWithNativeCode(severity, source, category, detail, nativeCode);
    }
}

void SolidSyslogStreamOpenHealth_Opened(struct SolidSyslogStreamOpenHealth* self)
{
    self->ReportedBeforeOpen = self->Reported;
    self->Reported = 0U;
}

void SolidSyslogStreamOpenHealth_Abandoned(struct SolidSyslogStreamOpenHealth* self)
{
    self->Reported = self->ReportedBeforeOpen;
}
