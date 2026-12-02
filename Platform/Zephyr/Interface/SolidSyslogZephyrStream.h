/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A TCP stream over a Zephyr socket, for a StreamSender. */
#ifndef SOLIDSYSLOGZEPHYRSTREAM_H
#define SOLIDSYSLOGZEPHYRSTREAM_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogTcpConnectTimeoutFunction.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogStream;

    /** Tunes SolidSyslogZephyrStream's bounded connect. */
    struct SolidSyslogZephyrStreamConfig
    {
        /** Per-attempt connect deadline in ms; NULL uses the
         *  SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS tunable. */
        SolidSyslogTcpConnectTimeoutFunction GetConnectTimeoutMs;
        void* ConnectTimeoutContext; /**< Passed back to GetConnectTimeoutMs unchanged; NULL is fine. */
    };

    /** Draw a stream from the pool; @p config may be NULL. An exhausted pool
     *  falls back to the shared NullStream. */
    struct SolidSyslogStream* SolidSyslogZephyrStream_Create(const struct SolidSyslogZephyrStreamConfig* config);
    /** Release the pool slot and close the socket. */
    void SolidSyslogZephyrStream_Destroy(struct SolidSyslogStream * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRSTREAM_H */
