/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* The declaration of the system call a channel crosses by, which Zephyr's
 * build reads, and the implementation the call reaches. Include
 * SolidSyslogZephyrChannelSyscall.h, which adds the call's body. */
#ifndef SOLIDSYSLOGZEPHYRCHANNELSUBMIT_H
#define SOLIDSYSLOGZEPHYRCHANNELSUBMIT_H

#include <stddef.h>

#include <zephyr/toolchain.h>

#include "SolidSyslogZephyrChannelPrivate.h"

struct SolidSyslogRequest;

/* Zephyr requires the name: z_impl_ followed by the call's own. */
static inline void z_impl_SolidSyslogZephyrChannel_SubmitRequest(size_t index, const struct SolidSyslogRequest* request)
{
    SolidSyslogZephyrChannel_LogRequest(index, request);
}

__syscall void SolidSyslogZephyrChannel_SubmitRequest(size_t index, const struct SolidSyslogRequest* request);

#endif /* SOLIDSYSLOGZEPHYRCHANNELSUBMIT_H */
