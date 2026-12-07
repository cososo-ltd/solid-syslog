/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrStream.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/net/tls_credentials.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTlsFingerprint.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrStreamErrors.h"
#include "SolidSyslogZephyrStreamPrivate.h"

struct SolidSyslogStream;

static bool ZephyrStream_TlsIsUsable(
    const struct SolidSyslogZephyrStreamTls* tls,
    const char* const * fingerprints,
    size_t fingerprintCount
);
static inline void ZephyrStream_ReportBadTls(enum SolidSyslogTlsStreamErrors code);
static bool ZephyrStream_EveryTagNamesSomething(const struct SolidSyslogZephyrStreamTls* tls);
static struct SolidSyslogStream* ZephyrStream_DrawFromPool(
    const struct SolidSyslogZephyrStreamConfig* config,
    const char* const * fingerprints,
    size_t fingerprintCount
);
static inline size_t ZephyrStream_IndexFromHandle(const struct SolidSyslogStream* base);
static inline void ZephyrStream_CleanupAtIndex(size_t index, void* context);

static bool ZephyrStream_InUse[SOLIDSYSLOG_TCP_STREAM_POOL_SIZE];
static struct SolidSyslogZephyrStream ZephyrStream_Pool[SOLIDSYSLOG_TCP_STREAM_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrStream_Allocator = {ZephyrStream_InUse, SOLIDSYSLOG_TCP_STREAM_POOL_SIZE};

struct SolidSyslogStream* SolidSyslogZephyrStream_Create(const struct SolidSyslogZephyrStreamConfig* config)
{
    return SolidSyslogZephyrStream_CreateWithFingerprints(config, NULL, 0U);
}

struct SolidSyslogStream* SolidSyslogZephyrStream_CreateWithFingerprints(
    const struct SolidSyslogZephyrStreamConfig* config,
    const char* const * fingerprints,
    size_t fingerprintCount
)
{
    struct SolidSyslogStream* handle = SolidSyslogNullStream_Get();
    const struct SolidSyslogZephyrStreamTls* tls = (config != NULL) ? config->Tls : NULL;
    if ((tls == NULL) || ZephyrStream_TlsIsUsable(tls, fingerprints, fingerprintCount))
    {
        handle = ZephyrStream_DrawFromPool(config, fingerprints, fingerprintCount);
    }
    return handle;
}

/* Checked here once, so Open reads the tags and the fingerprints as they stand. */
static bool ZephyrStream_TlsIsUsable(
    const struct SolidSyslogZephyrStreamTls* tls,
    const char* const * fingerprints,
    size_t fingerprintCount
)
{
    bool usable = false;
    if ((tls->SecurityTagCount == 0U) && (fingerprintCount == 0U))
    {
        ZephyrStream_ReportBadTls(SOLIDSYSLOG_TLS_STREAM_ERROR_NO_PEER_AUTHORISATION);
    }
    else if (!ZephyrStream_EveryTagNamesSomething(tls))
    {
        ZephyrStream_ReportBadTls(SOLIDSYSLOG_TLS_STREAM_ERROR_NULL_CREDENTIALS);
    }
    else if (!SolidSyslogTlsFingerprint_ListIsPresent(fingerprints, fingerprintCount))
    {
        ZephyrStream_ReportBadTls(SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_MALFORMED);
    }
    else
    {
        usable = true;
    }
    return usable;
}

static inline void ZephyrStream_ReportBadTls(enum SolidSyslogTlsStreamErrors code)
{
    ZephyrStream_ReportTls(SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY, SOLIDSYSLOG_CAT_BAD_CONFIG, code);
}

static bool ZephyrStream_EveryTagNamesSomething(const struct SolidSyslogZephyrStreamTls* tls)
{
    bool everyTagNamesSomething = (tls->SecurityTags != NULL) || (tls->SecurityTagCount == 0U);
    for (size_t index = 0U; everyTagNamesSomething && (index < tls->SecurityTagCount); index++)
    {
        everyTagNamesSomething = (tls->SecurityTags[index] != SEC_TAG_TLS_INVALID);
    }
    return everyTagNamesSomething;
}

static struct SolidSyslogStream* ZephyrStream_DrawFromPool(
    const struct SolidSyslogZephyrStreamConfig* config,
    const char* const * fingerprints,
    size_t fingerprintCount
)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrStream_Allocator);
    struct SolidSyslogStream* handle = SolidSyslogNullStream_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrStream_Allocator, index) == true)
    {
        SolidSyslogZephyrStream_Initialise(&ZephyrStream_Pool[index].Base, config, fingerprints, fingerprintCount);
        handle = &ZephyrStream_Pool[index].Base;
    }
    else
    {
        ZephyrStream_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_TCP_STREAM_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogZephyrStream_Destroy(struct SolidSyslogStream* base)
{
    size_t index = ZephyrStream_IndexFromHandle(base);
    bool released =
        SolidSyslogPoolAllocator_IndexIsValid(&ZephyrStream_Allocator, index) &&
        SolidSyslogPoolAllocator_FreeIfInUse(&ZephyrStream_Allocator, index, ZephyrStream_CleanupAtIndex, NULL);
    if (!released)
    {
        ZephyrStream_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_TCP_STREAM_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrStream_IndexFromHandle(const struct SolidSyslogStream* base)
{
    size_t result = SOLIDSYSLOG_TCP_STREAM_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_TCP_STREAM_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrStream_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrStream_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrStream_Cleanup(&ZephyrStream_Pool[index].Base);
}
