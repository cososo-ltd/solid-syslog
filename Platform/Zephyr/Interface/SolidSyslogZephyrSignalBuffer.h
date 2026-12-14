/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A Buffer that wraps another Buffer and gives a Zephyr semaphore after each
 *  Write, so that the thread calling SolidSyslog_Service can wait for a record
 *  where it would otherwise poll. */
#ifndef SOLIDSYSLOGZEPHYRSIGNALBUFFER_H
#define SOLIDSYSLOGZEPHYRSIGNALBUFFER_H

#include <zephyr/kernel.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogBuffer;

    /** Create a buffer over @p inner that gives @p signal once each Write has
     *  reached @p inner. Read and IsFull are the inner buffer's own. Both
     *  arguments must outlive the buffer. A NULL @p inner or a NULL @p signal
     *  is reported as SOLIDSYSLOG_CAT_BAD_CONFIG and Create returns the shared
     *  NullBuffer, as it does when the pool is exhausted. */
    struct SolidSyslogBuffer* SolidSyslogZephyrSignalBuffer_Create(
        struct SolidSyslogBuffer * inner,
        struct k_sem * signal
    );
    /** Release the pool slot. Neither the inner buffer nor the semaphore is
     *  touched; the caller owns both. */
    void SolidSyslogZephyrSignalBuffer_Destroy(struct SolidSyslogBuffer * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRSIGNALBUFFER_H */
