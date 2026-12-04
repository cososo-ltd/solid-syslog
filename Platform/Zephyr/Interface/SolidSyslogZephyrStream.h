/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A non-blocking TCP stream over a Zephyr socket, for a StreamSender.
 *
 *  What the stream does through its vtable is the substance:
 *
 *  - Open takes a socket, makes it non-blocking, and connects: immediate where
 *    the stack can answer at once, otherwise a bounded wait up to the config's
 *    GetConnectTimeoutMs (re-read each attempt, so a runtime-tunable value
 *    applies on the next reconnect), with the deferred result read back
 *    afterwards. Every failure closes the socket and reports which step gave
 *    up.
 *  - Send hands the buffer to zsock_send_all: all of it goes, waiting for room
 *    in the send window for no longer than the same deadline, or the send
 *    fails. Any failure is taken as a dead connection, so the stream closes
 *    itself and the sender reconnects on its next pass. Zephyr's TCP stack
 *    refuses a send to a peer that has closed its end, and the stream takes
 *    that as it does any other refusal.
 *  - Read answers the bytes read, 0 when nothing has arrived (connection
 *    kept), or tears the connection down on a peer close or a fault.
 *  - Version answers 0 for the stream's lifetime: nothing about a plain socket's
 *    own configuration moves at runtime.
 *
 *  Coalescing is off. Keepalive is on where the build has
 *  CONFIG_NET_TCP_KEEPALIVE, with its timings from the
 *  SOLIDSYSLOG_TCP_KEEPALIVE_* tunables; a build without it is asked for
 *  nothing more and nothing is reported. Any other option the stack declines
 *  is reported once per Open and the connection still stands. */
#ifndef SOLIDSYSLOGZEPHYRSTREAM_H
#define SOLIDSYSLOGZEPHYRSTREAM_H

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/net/tls_credentials.h>

#include "SolidSyslogExternC.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogTcpConnectTimeoutFunction.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** What makes a SolidSyslogZephyrStream a TLS stream. */
    struct SolidSyslogZephyrStreamTls
    {
        /** The security tags the credentials are registered under, in Zephyr's
         *  own type. Borrowed: the array must outlive the stream. */
        const sec_tag_t* SecurityTags;
        size_t SecurityTagCount; /**< How many tags SecurityTags holds. */
        const char* PeerHostname;
        bool VerifyPeerName;
        SolidSyslogStreamVersionFunction Version;
        void* VersionContext;
    };

    /** How long a SolidSyslogZephyrStream may wait on the collector. */
    struct SolidSyslogZephyrStreamConfig
    {
        /** The deadline in ms for a connect attempt, and for a send that
         *  waits for room in the send window; NULL uses the
         *  SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS tunable. */
        SolidSyslogTcpConnectTimeoutFunction GetConnectTimeoutMs;
        void* ConnectTimeoutContext; /**< Passed back to GetConnectTimeoutMs unchanged; NULL is fine. */
        /** NULL is plain TCP. Copied at Create. */
        const struct SolidSyslogZephyrStreamTls* Tls;
    };

    /** Draw a stream from the pool; @p config may be NULL. An exhausted pool
     *  falls back to the shared NullStream. */
    struct SolidSyslogStream* SolidSyslogZephyrStream_Create(const struct SolidSyslogZephyrStreamConfig* config);
    /** Release the pool slot and close the socket. */
    void SolidSyslogZephyrStream_Destroy(struct SolidSyslogStream * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRSTREAM_H */
