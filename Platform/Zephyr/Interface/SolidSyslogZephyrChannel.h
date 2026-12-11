/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A Channel over a Zephyr system call, for threads in user mode.
 *
 *  A user-mode thread holds none of the logger's memory. It logs with
 *  SolidSyslogChannel_Log, which builds a request from the thread's own
 *  memory, and the system call carries the request to supervisor mode, where
 *  the logger makes the record on the calling thread. In a build without
 *  CONFIG_USERSPACE the system call is a direct call, and the same
 *  application code logs the same way. */
#ifndef SOLIDSYSLOGZEPHYRCHANNEL_H
#define SOLIDSYSLOGZEPHYRCHANNEL_H

#include <zephyr/kernel.h>

#include "SolidSyslogExternC.h"
#include "SolidSyslogHeaderFieldFunction.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslog;
    struct SolidSyslogChannel;

    struct SolidSyslogZephyrChannelConfig
    {
        struct SolidSyslog* Logger; /**< The logger the channel reaches. It is kept in supervisor memory. */
        /** Writes the APP-NAME of what logs through this channel. It runs in
         *  the calling thread's own mode, so in user mode it and its context
         *  must be memory that thread can read. NULL gives NILVALUE. */
        SolidSyslogHeaderFieldFunction GetAppName;
        void* GetAppNameContext; /**< Passed to GetAppName unchanged. */
        SolidSyslogHeaderFieldFunction GetProcessId; /**< As GetAppName, for PROCID. */
        void* GetProcessIdContext; /**< Passed to GetProcessId unchanged. */
    };

    /** Call from supervisor mode, before the threads that log through the
     *  channel drop to user mode. A NULL config or Logger, or an exhausted
     *  pool, is reported and gives a channel that carries nothing. */
    struct SolidSyslogChannel* SolidSyslogZephyrChannel_Create(const struct SolidSyslogZephyrChannelConfig* config);
    /** Release the pool slot, from supervisor mode. Stop logging through
     *  the handle first: a later Create can give the slot to another
     *  channel, which the handle then reaches. */
    void SolidSyslogZephyrChannel_Destroy(struct SolidSyslogChannel * base);

    /** Where the channels live. Add it to each memory domain whose threads
     *  log through one. It exists only in a build with CONFIG_USERSPACE. */
    extern struct k_mem_partition SolidSyslogZephyrChannelPartition;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRCHANNEL_H */
