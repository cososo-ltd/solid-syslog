/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* Built only where the peer inspection is, so that a build which cannot check
 * a fingerprint has no way to be given one. */

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrStream.h"
#include "SolidSyslogZephyrStreamPrivate.h"

struct SolidSyslogStream;

static inline bool ZephyrStreamPinned_IsTls(const struct SolidSyslogZephyrStreamConfig* config);

struct SolidSyslogStream* SolidSyslogZephyrStream_CreatePinned(
    const struct SolidSyslogZephyrStreamConfig* config,
    const char* const * fingerprints,
    size_t fingerprintCount
)
{
    struct SolidSyslogStream* handle = SolidSyslogNullStream_Get();
    if (ZephyrStreamPinned_IsTls(config))
    {
        handle = SolidSyslogZephyrStream_CreateWithFingerprints(config, fingerprints, fingerprintCount);
    }
    else
    {
        ZephyrStream_ReportTls(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_TLS_STREAM_ERROR_NULL_CONFIG
        );
    }
    return handle;
}

static inline bool ZephyrStreamPinned_IsTls(const struct SolidSyslogZephyrStreamConfig* config)
{
    return (config != NULL) && (config->Tls != NULL);
}
