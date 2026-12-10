/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* The system call a channel crosses by. Zephyr's build reads the declaration
 * and generates the header included at the foot, which holds the call's body:
 * a trap from user mode, and a call to the implementation from supervisor
 * mode or in a build without CONFIG_USERSPACE. */
#ifndef SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H
#define SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H

#include <stddef.h>

#include <zephyr/toolchain.h>

#include "SolidSyslogZephyrChannelPrivate.h"

struct SolidSyslogRequest;

/* Zephyr fixes the name: z_impl_ and the call's own. */
static inline void z_impl_SolidSyslogZephyrChannel_SubmitRequest(size_t index, const struct SolidSyslogRequest* request)
{
    SolidSyslogZephyrChannel_LogRequest(index, request);
}

__syscall void SolidSyslogZephyrChannel_SubmitRequest(size_t index, const struct SolidSyslogRequest* request);

#include <zephyr/syscalls/SolidSyslogZephyrChannelSyscall.h>

#endif /* SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H */
