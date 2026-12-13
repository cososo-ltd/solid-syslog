/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* The system call a channel crosses by. Zephyr's build generates the call's
 * body from the declaration, as a header that must follow it: a trap from
 * user mode, and a call to the implementation from supervisor mode or in a
 * build without CONFIG_USERSPACE. */
#ifndef SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H
#define SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H

#include "SolidSyslogZephyrChannelSubmit.h"

#include <zephyr/syscalls/SolidSyslogZephyrChannelSubmit.h>

#endif /* SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H */
