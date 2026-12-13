/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannel.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <sys/un.h>

#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullChannel.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPosixChannelPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

static bool PosixChannel_ConfigIsValid(const struct SolidSyslogPosixChannelConfig* config);
static inline bool PosixChannel_PathFitsAnAddress(const char* path);
static inline size_t PosixChannel_IndexFromHandle(const struct SolidSyslogChannel* base);
static inline void PosixChannel_CleanupAtIndex(size_t index, void* context);

static bool PosixChannel_InUse[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslogPosixChannel PosixChannel_Pool[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslogPoolAllocator PosixChannel_Allocator = {PosixChannel_InUse, SOLIDSYSLOG_CHANNEL_POOL_SIZE};

struct SolidSyslogChannel* SolidSyslogPosixChannel_Create(const struct SolidSyslogPosixChannelConfig* config)
{
    struct SolidSyslogChannel* handle = SolidSyslogNullChannel_Get();

    if (PosixChannel_ConfigIsValid(config))
    {
        size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&PosixChannel_Allocator);

        if (SolidSyslogPoolAllocator_IndexIsValid(&PosixChannel_Allocator, index) == false)
        {
            PosixChannel_Report(
                SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
                SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
                SOLIDSYSLOG_CHANNEL_ERROR_POOL_EXHAUSTED
            );
        }
        else if (SolidSyslogPosixChannel_Initialise(&PosixChannel_Pool[index], config))
        {
            handle = &PosixChannel_Pool[index].Base;
        }
        else
        {
            (void) SolidSyslogPoolAllocator_FreeIfInUse(&PosixChannel_Allocator, index, NULL, NULL);
        }
    }

    return handle;
}

static bool PosixChannel_ConfigIsValid(const struct SolidSyslogPosixChannelConfig* config)
{
    bool valid = false;

    if (config == NULL)
    {
        PosixChannel_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_CONFIG
        );
    }
    else if (config->SocketPath == NULL)
    {
        PosixChannel_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_SOCKET_PATH
        );
    }
    else if (!PosixChannel_PathFitsAnAddress(config->SocketPath))
    {
        PosixChannel_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_TOO_LONG
        );
    }
    else
    {
        valid = true;
    }

    return valid;
}

static inline bool PosixChannel_PathFitsAnAddress(const char* path)
{
    return strlen(path) < sizeof(((struct sockaddr_un*) NULL)->sun_path);
}

void SolidSyslogPosixChannel_Destroy(struct SolidSyslogChannel* base)
{
    size_t index = PosixChannel_IndexFromHandle(base);
    bool released =
        SolidSyslogPoolAllocator_IndexIsValid(&PosixChannel_Allocator, index) &&
        SolidSyslogPoolAllocator_FreeIfInUse(&PosixChannel_Allocator, index, PosixChannel_CleanupAtIndex, NULL);
    if (!released)
    {
        PosixChannel_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t PosixChannel_IndexFromHandle(const struct SolidSyslogChannel* base)
{
    size_t result = SOLIDSYSLOG_CHANNEL_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_CHANNEL_POOL_SIZE; poolIndex++)
    {
        if (base == &PosixChannel_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void PosixChannel_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogPosixChannel_Cleanup(&PosixChannel_Pool[index].Base);
}
