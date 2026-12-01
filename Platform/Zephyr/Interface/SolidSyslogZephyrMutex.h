/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A Mutex over a Zephyr k_mutex, for buffers shared between threads.
 *
 *  A k_mutex may be locked again by the thread that holds it, and its holder
 *  inherits the priority of a higher-priority waiter, up to
 *  CONFIG_PRIORITY_CEILING. It is not for an interrupt handler. */
#ifndef SOLIDSYSLOGZEPHYRMUTEX_H
#define SOLIDSYSLOGZEPHYRMUTEX_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogMutex;

    /** Create takes no config; an exhausted pool falls back to the shared
     *  NullMutex, whose Lock and Unlock are no-ops. */
    struct SolidSyslogMutex* SolidSyslogZephyrMutex_Create(void);
    /** Release the pool slot. Zephyr has no call that deletes a mutex, so one
     *  that is held, or waited on, must not be destroyed. */
    void SolidSyslogZephyrMutex_Destroy(struct SolidSyslogMutex * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRMUTEX_H */
