/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrHmacSha256Policy.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrHmacSha256PolicyErrors.h"
#include "SolidSyslogZephyrHmacSha256PolicyPrivate.h"
#include "SolidSyslogNullSecurityPolicy.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogTunables.h"

static inline bool ZephyrHmacSha256Policy_ConfigIsValid(const struct SolidSyslogZephyrHmacSha256PolicyConfig* config);
static inline size_t ZephyrHmacSha256Policy_IndexFromHandle(const struct SolidSyslogSecurityPolicy* base);
static inline void ZephyrHmacSha256Policy_CleanupAtIndex(size_t index, void* context);

static bool ZephyrHmacSha256Policy_InUse[SOLIDSYSLOG_HMAC_SHA256_POLICY_POOL_SIZE];
static struct SolidSyslogZephyrHmacSha256Policy ZephyrHmacSha256Policy_Pool[SOLIDSYSLOG_HMAC_SHA256_POLICY_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrHmacSha256Policy_Allocator = {
    ZephyrHmacSha256Policy_InUse,
    SOLIDSYSLOG_HMAC_SHA256_POLICY_POOL_SIZE
};

struct SolidSyslogSecurityPolicy* SolidSyslogZephyrHmacSha256Policy_Create(
    const struct SolidSyslogZephyrHmacSha256PolicyConfig* config
)
{
    struct SolidSyslogSecurityPolicy* handle = SolidSyslogNullSecurityPolicy_Get();
    if (ZephyrHmacSha256Policy_ConfigIsValid(config))
    {
        size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrHmacSha256Policy_Allocator);
        if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrHmacSha256Policy_Allocator, index) == true)
        {
            SolidSyslogZephyrHmacSha256Policy_Initialise(&ZephyrHmacSha256Policy_Pool[index].Base, config);
            handle = &ZephyrHmacSha256Policy_Pool[index].Base;
        }
        else
        {
            ZephyrHmacSha256Policy_Report(
                SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
                SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
                SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_POOL_EXHAUSTED
            );
        }
    }
    else
    {
        ZephyrHmacSha256Policy_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_BAD_CONFIG
        );
    }
    return handle;
}

void SolidSyslogZephyrHmacSha256Policy_Destroy(struct SolidSyslogSecurityPolicy* base)
{
    size_t index = ZephyrHmacSha256Policy_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&ZephyrHmacSha256Policy_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &ZephyrHmacSha256Policy_Allocator,
                        index,
                        ZephyrHmacSha256Policy_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        ZephyrHmacSha256Policy_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline bool ZephyrHmacSha256Policy_ConfigIsValid(const struct SolidSyslogZephyrHmacSha256PolicyConfig* config)
{
    return (config != NULL) && (config->Key != PSA_KEY_ID_NULL);
}

static inline size_t ZephyrHmacSha256Policy_IndexFromHandle(const struct SolidSyslogSecurityPolicy* base)
{
    size_t result = SOLIDSYSLOG_HMAC_SHA256_POLICY_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_HMAC_SHA256_POLICY_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrHmacSha256Policy_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrHmacSha256Policy_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrHmacSha256Policy_Cleanup(&ZephyrHmacSha256Policy_Pool[index].Base);
}
