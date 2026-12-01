/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  An AtomicCounter over Zephyr's atomic_t, backing the RFC 5424 sequenceId. */
#ifndef SOLIDSYSLOGZEPHYRATOMICCOUNTER_H
#define SOLIDSYSLOGZEPHYRATOMICCOUNTER_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogAtomicCounter;

    /** Create takes no config; an exhausted pool falls back to the shared
     *  NullAtomicCounter, whose Increment returns 1 unconditionally. */
    struct SolidSyslogAtomicCounter* SolidSyslogZephyrAtomicCounter_Create(void);
    /** Release the pool slot; the counter's state is discarded. */
    void SolidSyslogZephyrAtomicCounter_Destroy(struct SolidSyslogAtomicCounter * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRATOMICCOUNTER_H */
