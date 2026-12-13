/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannelReceiver.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/un.h>

#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPosixChannelReceiverPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"

static bool PosixChannelReceiver_ConfigIsValid(const struct SolidSyslogPosixChannelReceiverConfig* config);
static inline bool PosixChannelReceiver_PathFitsAnAddress(const char* path);
static bool PosixChannelReceiver_PathIsFreeOrASocket(const char* path);
static inline size_t PosixChannelReceiver_IndexFromHandle(const struct SolidSyslogPosixChannelReceiver* receiver);
static inline void PosixChannelReceiver_CleanupAtIndex(size_t index, void* context);

static bool PosixChannelReceiver_InUse[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslogPosixChannelReceiver PosixChannelReceiver_Pool[SOLIDSYSLOG_CHANNEL_POOL_SIZE];
static struct SolidSyslogPoolAllocator PosixChannelReceiver_Allocator = {
    PosixChannelReceiver_InUse,
    SOLIDSYSLOG_CHANNEL_POOL_SIZE
};

struct SolidSyslogPosixChannelReceiver* SolidSyslogPosixChannelReceiver_Create(
    const struct SolidSyslogPosixChannelReceiverConfig* config
)
{
    /* What Create returns when it cannot make one: a receiver with no socket. */
    static struct SolidSyslogPosixChannelReceiver fallback = {
        .Fd = SOLIDSYSLOG_POSIX_CHANNEL_RECEIVER_NO_SOCKET,
    };
    struct SolidSyslogPosixChannelReceiver* handle = &fallback;

    if (PosixChannelReceiver_ConfigIsValid(config))
    {
        size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&PosixChannelReceiver_Allocator);

        if (SolidSyslogPoolAllocator_IndexIsValid(&PosixChannelReceiver_Allocator, index) == false)
        {
            PosixChannelReceiver_Report(
                SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
                SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
                SOLIDSYSLOG_CHANNEL_ERROR_POOL_EXHAUSTED
            );
        }
        else if (SolidSyslogPosixChannelReceiver_Initialise(&PosixChannelReceiver_Pool[index], config))
        {
            handle = &PosixChannelReceiver_Pool[index];
        }
        else
        {
            (void) SolidSyslogPoolAllocator_FreeIfInUse(&PosixChannelReceiver_Allocator, index, NULL, NULL);
        }
    }

    return handle;
}

static bool PosixChannelReceiver_ConfigIsValid(const struct SolidSyslogPosixChannelReceiverConfig* config)
{
    bool valid = false;

    if (config == NULL)
    {
        PosixChannelReceiver_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_CONFIG
        );
    }
    else if (config->Logger == NULL)
    {
        PosixChannelReceiver_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_LOGGER
        );
    }
    else if (config->SocketPath == NULL)
    {
        PosixChannelReceiver_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_SOCKET_PATH
        );
    }
    else if (!PosixChannelReceiver_PathFitsAnAddress(config->SocketPath))
    {
        PosixChannelReceiver_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_TOO_LONG
        );
    }
    else if (!PosixChannelReceiver_PathIsFreeOrASocket(config->SocketPath))
    {
        PosixChannelReceiver_Report(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_NOT_A_SOCKET
        );
    }
    else
    {
        valid = true;
    }

    return valid;
}

static inline bool PosixChannelReceiver_PathFitsAnAddress(const char* path)
{
    return strlen(path) < sizeof(((struct sockaddr_un*) NULL)->sun_path);
}

/* Create removes what is at the path, so it goes on only where that is known
 * to be a socket an earlier receiver left, or nothing. */
static bool PosixChannelReceiver_PathIsFreeOrASocket(const char* path)
{
    struct stat found;
    int status = lstat(path, &found);
    int lstatErrno = (status != 0) ? errno : 0;

    return (status == 0) ? S_ISSOCK(found.st_mode) : (lstatErrno == ENOENT);
}

void SolidSyslogPosixChannelReceiver_Destroy(struct SolidSyslogPosixChannelReceiver* receiver)
{
    size_t index = PosixChannelReceiver_IndexFromHandle(receiver);
    bool released = SolidSyslogPoolAllocator_IndexIsValid(&PosixChannelReceiver_Allocator, index) &&
                    SolidSyslogPoolAllocator_FreeIfInUse(
                        &PosixChannelReceiver_Allocator,
                        index,
                        PosixChannelReceiver_CleanupAtIndex,
                        NULL
                    );
    if (!released)
    {
        PosixChannelReceiver_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t PosixChannelReceiver_IndexFromHandle(const struct SolidSyslogPosixChannelReceiver* receiver)
{
    size_t result = SOLIDSYSLOG_CHANNEL_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_CHANNEL_POOL_SIZE; poolIndex++)
    {
        if (receiver == &PosixChannelReceiver_Pool[poolIndex])
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void PosixChannelReceiver_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogPosixChannelReceiver_Cleanup(&PosixChannelReceiver_Pool[index]);
}
