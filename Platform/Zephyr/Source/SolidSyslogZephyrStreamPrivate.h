/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRSTREAMPRIVATE_H
#define SOLIDSYSLOGZEPHYRSTREAMPRIVATE_H

#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogStreamDefinition.h"
#include "SolidSyslogStreamOpenHealth.h"
#include "SolidSyslogZephyrStream.h"
#include "SolidSyslogZephyrStreamErrors.h"
#include "SolidSyslogZephyrTlsPeerInspection.h"

struct SolidSyslogZephyrStream
{
    struct SolidSyslogStream Base;
    struct SolidSyslogZephyrStreamConfig Config;
    int Fd;
    int Protocol;
    struct SolidSyslogZephyrStreamTls Tls;
    struct SolidSyslogZephyrTlsPeerInspection Inspection;
    struct SolidSyslogStreamOpenHealth OpenHealth;
};

void SolidSyslogZephyrStream_Initialise(
    struct SolidSyslogStream* base,
    const struct SolidSyslogZephyrStreamConfig* config
);
void SolidSyslogZephyrStream_Cleanup(struct SolidSyslogStream* base);

static inline void ZephyrStream_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogTcpStreamErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrStreamErrorSource, category, (int32_t) code);
}

static inline void ZephyrStream_ReportTls(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogTlsStreamErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrStreamTlsErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRSTREAMPRIVATE_H */
