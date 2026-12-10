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

static inline void ZephyrChannel_OopsUnlessReadable(const struct SolidSyslogRequestText* text);

/* Zephyr fixes the name: z_vrfy_ and the call's own. The request is copied
 * before anything in it is believed, so a caller that changes it afterwards
 * changes nothing here; what the texts say is not checked. */
static inline void z_vrfy_SolidSyslogZephyrChannel_SubmitRequest(size_t index, const struct SolidSyslogRequest* request)
{
    struct SolidSyslogRequest copy;

    K_OOPS(k_usermode_from_copy(&copy, request, sizeof(copy)) != 0);
    ZephyrChannel_OopsUnlessReadable(&copy.MessageId);
    ZephyrChannel_OopsUnlessReadable(&copy.Msg);
    ZephyrChannel_OopsUnlessReadable(&copy.AppName);
    ZephyrChannel_OopsUnlessReadable(&copy.ProcessId);
    ZephyrChannel_OopsUnlessReadable(&copy.Sd);

    z_impl_SolidSyslogZephyrChannel_SubmitRequest(index, &copy);
}

/* An absent text is never read, so it has nothing to check. */
static inline void ZephyrChannel_OopsUnlessReadable(const struct SolidSyslogRequestText* text)
{
    if (text->Length > 0U)
    {
        K_OOPS(K_SYSCALL_MEMORY_READ(text->Bytes, text->Length));
    }
}

#include <zephyr/syscalls/SolidSyslogZephyrChannel_SubmitRequest_mrsh.c>

#endif /* CONFIG_USERSPACE */
