/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* What only a build with user mode has: the partition the channels live in,
 * and the system call's verification function. */

#include <zephyr/kernel.h>

#if defined(CONFIG_USERSPACE)

#include <stddef.h>

#include <zephyr/app_memory/app_memdomain.h>
#include <zephyr/internal/syscall_handler.h>

#include "SolidSyslogRequest.h"
#include "SolidSyslogZephyrChannel.h"
#include "SolidSyslogZephyrChannelSyscall.h"

K_APPMEM_PARTITION_DEFINE(SolidSyslogZephyrChannelPartition);

/* Zephyr fixes the name: z_vrfy_ and the call's own. */
static inline void z_vrfy_SolidSyslogZephyrChannel_SubmitRequest(size_t index, const struct SolidSyslogRequest* request)
{
    struct SolidSyslogRequest copy;

    K_OOPS(k_usermode_from_copy(&copy, request, sizeof(copy)) != 0);

    z_impl_SolidSyslogZephyrChannel_SubmitRequest(index, &copy);
}

#include <zephyr/syscalls/SolidSyslogZephyrChannel_SubmitRequest_mrsh.c>

#endif /* CONFIG_USERSPACE */
