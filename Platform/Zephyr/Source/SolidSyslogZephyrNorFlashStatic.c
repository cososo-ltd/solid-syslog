/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrNorFlash.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullNorFlash.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrNorFlashErrors.h"
#include "SolidSyslogZephyrNorFlashPrivate.h"

struct SolidSyslogNorFlash;

static struct SolidSyslogNorFlash* ZephyrNorFlash_CreateInSlot(uint8_t partitionId);
static inline size_t ZephyrNorFlash_IndexFromHandle(const struct SolidSyslogNorFlash* base);
static inline void ZephyrNorFlash_CleanupAtIndex(size_t index, void* context);

static bool ZephyrNorFlash_InUse[SOLIDSYSLOG_NOR_FLASH_POOL_SIZE];
static struct SolidSyslogZephyrNorFlash ZephyrNorFlash_Pool[SOLIDSYSLOG_NOR_FLASH_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrNorFlash_Allocator = {
    ZephyrNorFlash_InUse,
    SOLIDSYSLOG_NOR_FLASH_POOL_SIZE
};

struct SolidSyslogNorFlash* SolidSyslogZephyrNorFlash_Create(const struct SolidSyslogZephyrNorFlashConfig* config)
{
    struct SolidSyslogNorFlash* result = SolidSyslogNullNorFlash_Get();

    if (config == NULL)
    {
        ZephyrNorFlash_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_NULL_CONFIG
        );
    }
    else
    {
        result = ZephyrNorFlash_CreateInSlot(config->PartitionId);
    }

    return result;
}

static struct SolidSyslogNorFlash* ZephyrNorFlash_CreateInSlot(uint8_t partitionId)
{
    struct SolidSyslogNorFlash* result = SolidSyslogNullNorFlash_Get();
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrNorFlash_Allocator);

    if (!SolidSyslogPoolAllocator_IndexIsValid(&ZephyrNorFlash_Allocator, index))
    {
        ZephyrNorFlash_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_POOL_EXHAUSTED
        );
    }
    else if (SolidSyslogZephyrNorFlash_Initialise(&ZephyrNorFlash_Pool[index].Base, partitionId))
    {
        result = &ZephyrNorFlash_Pool[index].Base;
    }
    else
    {
        /* Give the slot straight back. A device that was not ready may be at
         * the next Create, and holding the slot would turn one refusal into
         * pool exhaustion for it. Initialise has already reported why. */
        (void) SolidSyslogPoolAllocator_FreeIfInUse(
            &ZephyrNorFlash_Allocator,
            index,
            ZephyrNorFlash_CleanupAtIndex,
            NULL
        );
    }

    return result;
}

void SolidSyslogZephyrNorFlash_Destroy(struct SolidSyslogNorFlash* base)
{
    size_t index = ZephyrNorFlash_IndexFromHandle(base);
    bool released =
        SolidSyslogPoolAllocator_IndexIsValid(&ZephyrNorFlash_Allocator, index) &&
        SolidSyslogPoolAllocator_FreeIfInUse(&ZephyrNorFlash_Allocator, index, ZephyrNorFlash_CleanupAtIndex, NULL);
    if (!released)
    {
        ZephyrNorFlash_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrNorFlash_IndexFromHandle(const struct SolidSyslogNorFlash* base)
{
    size_t result = SOLIDSYSLOG_NOR_FLASH_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_NOR_FLASH_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrNorFlash_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrNorFlash_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrNorFlash_Cleanup(&ZephyrNorFlash_Pool[index].Base);
}
