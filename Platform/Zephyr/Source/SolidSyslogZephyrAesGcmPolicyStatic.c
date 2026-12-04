/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrAesGcmPolicy.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrAesGcmPolicyErrors.h"
#include "SolidSyslogZephyrAesGcmPolicyPrivate.h"
#include "SolidSyslogNullSecurityPolicy.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogTunables.h"

static inline bool ZephyrAesGcmPolicy_ConfigIsValid(const struct SolidSyslogZephyrAesGcmPolicyConfig* config);
static inline size_t ZephyrAesGcmPolicy_IndexFromHandle(const struct SolidSyslogSecurityPolicy* base);
static inline void ZephyrAesGcmPolicy_CleanupAtIndex(size_t index, void* context);

static bool ZephyrAesGcmPolicy_InUse[SOLIDSYSLOG_AES_GCM_POLICY_POOL_SIZE];
static struct SolidSyslogZephyrAesGcmPolicy ZephyrAesGcmPolicy_Pool[SOLIDSYSLOG_AES_GCM_POLICY_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrAesGcmPolicy_Allocator = {
    ZephyrAesGcmPolicy_InUse,
    SOLIDSYSLOG_AES_GCM_POLICY_POOL_SIZE
};

struct SolidSyslogSecurityPolicy* SolidSyslogZephyrAesGcmPolicy_Create(
    const struct SolidSyslogZephyrAesGcmPolicyConfig* config
)
{
    struct SolidSyslogSecurityPolicy* handle = SolidSyslogNullSecurityPolicy_Get();
    if (ZephyrAesGcmPolicy_ConfigIsValid(config))
    {
        size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrAesGcmPolicy_Allocator);
        if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrAesGcmPolicy_Allocator, index) == true)
        {
            SolidSyslogZephyrAesGcmPolicy_Initialise(&ZephyrAesGcmPolicy_Pool[index].Base, config);
            handle = &ZephyrAesGcmPolicy_Pool[index].Base;
        }
        else
        {
            ZephyrAesGcmPolicy_Report(
                SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
                SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
                SOLIDSYSLOG_AES_GCM_POLICY_ERROR_POOL_EXHAUSTED
            );
        }
    }
    else
    {
        ZephyrAesGcmPolicy_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_AES_GCM_POLICY_ERROR_BAD_CONFIG
        );
    }
    return handle;
}

void SolidSyslogZephyrAesGcmPolicy_Destroy(struct SolidSyslogSecurityPolicy* base)
{
    size_t index = ZephyrAesGcmPolicy_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&ZephyrAesGcmPolicy_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &ZephyrAesGcmPolicy_Allocator,
                        index,
                        ZephyrAesGcmPolicy_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        ZephyrAesGcmPolicy_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_AES_GCM_POLICY_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline bool ZephyrAesGcmPolicy_ConfigIsValid(const struct SolidSyslogZephyrAesGcmPolicyConfig* config)
{
    return (config != NULL) && (config->Key != PSA_KEY_ID_NULL);
}

static inline size_t ZephyrAesGcmPolicy_IndexFromHandle(const struct SolidSyslogSecurityPolicy* base)
{
    size_t result = SOLIDSYSLOG_AES_GCM_POLICY_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_AES_GCM_POLICY_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrAesGcmPolicy_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrAesGcmPolicy_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrAesGcmPolicy_Cleanup(&ZephyrAesGcmPolicy_Pool[index].Base);
}
