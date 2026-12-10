/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrChannel.h"

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/app_memory/app_memdomain.h>

#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullChannel.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrChannelPrivate.h"

struct SolidSyslog;

static inline struct SolidSyslogChannel* ZephyrChannel_Fallback(void);
static inline size_t ZephyrChannel_IndexFromHandle(const struct SolidSyslogChannel* base);
static inline void ZephyrChannel_CleanupAtIndex(size_t index, void* context);

/* The pool is where a user-mode thread can read it. What says which slots
 * are taken, and which logger each reaches, is not. */
static bool ZephyrChannel_InUse[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslog* ZephyrChannel_Loggers[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
K_APP_BMEM(SolidSyslogZephyrChannelPartition)
static struct SolidSyslogZephyrChannel ZephyrChannel_Pool[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
K_APP_BMEM(SolidSyslogZephyrChannelPartition)
static struct SolidSyslogChannel ZephyrChannel_NullChannel;
static struct SolidSyslogPoolAllocator ZephyrChannel_Allocator = {ZephyrChannel_InUse, SOLIDSYSLOG_CHANNEL_POOL_SIZE};

struct SolidSyslogChannel* SolidSyslogZephyrChannel_Create(const struct SolidSyslogZephyrChannelConfig* config)
{
    struct SolidSyslogChannel* handle = ZephyrChannel_Fallback();

    if (config == NULL)
    {
        ZephyrChannel_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_CONFIG
        );
    }
    else if (config->Logger == NULL)
    {
        ZephyrChannel_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_LOGGER
        );
    }
    else
    {
        size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrChannel_Allocator);

        if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrChannel_Allocator, index) == true)
        {
            ZephyrChannel_Loggers[index] = config->Logger;
            SolidSyslogZephyrChannel_Initialise(&ZephyrChannel_Pool[index], index, config);
            handle = &ZephyrChannel_Pool[index].Base;
        }
        else
        {
            ZephyrChannel_Report(
                SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
                SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
                SOLIDSYSLOG_CHANNEL_ERROR_POOL_EXHAUSTED
            );
        }
    }

    return handle;
}

/* The channel Create returns when it cannot make one. Core's Null object is
 * in memory a user-mode thread cannot read, so its content is kept here. */
static inline struct SolidSyslogChannel* ZephyrChannel_Fallback(void)
{
    ZephyrChannel_NullChannel = *SolidSyslogNullChannel_Get();

    return &ZephyrChannel_NullChannel;
}

void SolidSyslogZephyrChannel_Destroy(struct SolidSyslogChannel* base)
{
    size_t index = ZephyrChannel_IndexFromHandle(base);
    bool released =
        SolidSyslogPoolAllocator_IndexIsValid(&ZephyrChannel_Allocator, index) &&
        SolidSyslogPoolAllocator_FreeIfInUse(&ZephyrChannel_Allocator, index, ZephyrChannel_CleanupAtIndex, NULL);
    if (!released)
    {
        ZephyrChannel_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrChannel_IndexFromHandle(const struct SolidSyslogChannel* base)
{
    size_t result = SOLIDSYSLOG_CHANNEL_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_CHANNEL_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrChannel_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrChannel_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    ZephyrChannel_Loggers[index] = NULL;
    SolidSyslogZephyrChannel_Cleanup(&ZephyrChannel_Pool[index].Base);
}

void SolidSyslogZephyrChannel_LogRequest(size_t index, const struct SolidSyslogRequest* request)
{
    struct SolidSyslog* logger = NULL;

    /* The index came from memory a user-mode thread can write. */
    if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrChannel_Allocator, index) == true)
    {
        logger = ZephyrChannel_Loggers[index];
    }

    SolidSyslog_LogRequest(logger, request);
}
