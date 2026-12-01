/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrAddress.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrAddressErrors.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogAddress;

static inline struct SolidSyslogAddress* ZephyrAddress_HandleFromIndex(size_t index);
static inline size_t ZephyrAddress_IndexFromHandle(const struct SolidSyslogAddress* base);
static inline void ZephyrAddress_CleanupAtIndex(size_t index, void* context);

static bool ZephyrAddress_InUse[SOLIDSYSLOG_ADDRESS_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrAddress_Allocator = {
    ZephyrAddress_InUse,
    SOLIDSYSLOG_ADDRESS_POOL_SIZE
};

struct SolidSyslogAddress* SolidSyslogZephyrAddress_Create(void)
{
    /* TU-private fallback returned when the pool is exhausted. Sized as a real
     * SolidSyslogZephyrAddress so a Resolver overwrite at the exhausted-fallback
     * call site is bounded - same sockaddr_in storage as any pooled slot. */
    static struct SolidSyslogZephyrAddress fallback;

    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrAddress_Allocator);
    struct SolidSyslogAddress* handle = (struct SolidSyslogAddress*) &fallback;
    if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrAddress_Allocator, index) == true)
    {
        handle = ZephyrAddress_HandleFromIndex(index);
        SolidSyslogZephyrAddress_Initialise(handle);
    }
    else
    {
        ZephyrAddress_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_ADDRESS_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

static inline struct SolidSyslogAddress* ZephyrAddress_HandleFromIndex(size_t index)
{
    static struct SolidSyslogZephyrAddress pool[SOLIDSYSLOG_ADDRESS_POOL_SIZE];
    return (struct SolidSyslogAddress*) &pool[index];
}

void SolidSyslogZephyrAddress_Destroy(struct SolidSyslogAddress* base)
{
    size_t index = ZephyrAddress_IndexFromHandle(base);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&ZephyrAddress_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &ZephyrAddress_Allocator,
                        index,
                        ZephyrAddress_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        ZephyrAddress_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_ADDRESS_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrAddress_IndexFromHandle(const struct SolidSyslogAddress* base)
{
    size_t result = SOLIDSYSLOG_ADDRESS_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_ADDRESS_POOL_SIZE; poolIndex++)
    {
        if (base == ZephyrAddress_HandleFromIndex(poolIndex))
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrAddress_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrAddress_Cleanup(ZephyrAddress_HandleFromIndex(index));
}
