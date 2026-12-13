/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* What only a build with user mode has: the system call's verification
 * function, with the unmarshalling Zephyr generates for it, and the partition
 * the channels live in. */

#include <zephyr/kernel.h>

#if defined(CONFIG_USERSPACE)

#include <zephyr/app_memory/app_memdomain.h>

#include "SolidSyslogZephyrChannel.h"
#include "SolidSyslogZephyrChannelVerifier.h"

// NOLINTNEXTLINE(bugprone-suspicious-include) -- Zephyr generates the unmarshalling as a .c for this file to include
#include <zephyr/syscalls/SolidSyslogZephyrChannel_SubmitRequest_mrsh.c>

K_APPMEM_PARTITION_DEFINE(SolidSyslogZephyrChannelPartition);

#endif /* CONFIG_USERSPACE */
