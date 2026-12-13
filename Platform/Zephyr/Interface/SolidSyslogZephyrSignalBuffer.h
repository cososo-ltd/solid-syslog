/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A Buffer that wraps another Buffer and gives a Zephyr semaphore after each
 *  Write, so that the thread calling SolidSyslog_Service can wait for a record
 *  where it would otherwise poll. */
#ifndef SOLIDSYSLOGZEPHYRSIGNALBUFFER_H
#define SOLIDSYSLOGZEPHYRSIGNALBUFFER_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogBuffer;
    struct k_sem;

    /** Create a buffer over @p inner that gives @p signal after each Write.
     *  Both must outlive the buffer. An exhausted pool falls back to the
     *  shared NullBuffer. */
    struct SolidSyslogBuffer* SolidSyslogZephyrSignalBuffer_Create(struct SolidSyslogBuffer * inner, struct k_sem * signal);
    /** Release the pool slot. Neither the inner buffer nor the semaphore is
     *  touched; the caller owns both. */
    void SolidSyslogZephyrSignalBuffer_Destroy(struct SolidSyslogBuffer * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRSIGNALBUFFER_H */
