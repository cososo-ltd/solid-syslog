/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A non-blocking stream over a Zephyr socket, for a StreamSender: plain TCP,
 *  or TLS where the config carries a TLS block.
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
 *  A TLS stream takes a TLS socket in place of the TCP one and hands Zephyr
 *  the block's security tags and peer name before it connects. Zephyr runs
 *  the handshake inside the connect and holds the credentials: the stream
 *  sees tags and never key material. Zephyr verifies the peer where a tag
 *  holds a trust anchor, and the stream does where none does and the block
 *  has fingerprints. What differs:
 *
 *  - Open is bounded by Zephyr's CONFIG_NET_SOCKETS_CONNECT_TIMEOUT and then
 *    CONFIG_NET_SOCKETS_TLS_CONNECT_TIMEOUT, not by GetConnectTimeoutMs.
 *  - A handshake Zephyr abandons, or that runs out of time, is reported under
 *    SolidSyslogZephyrStreamTlsErrorSource, as are settings Zephyr will not
 *    take. A connection that is refused or not answered is reported as a
 *    plain stream's is.
 *  - Version answers what the block's Version does.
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

    /** What makes a SolidSyslogZephyrStream a TLS stream, and what authorises
     *  its peer: trust anchors registered under the tags, fingerprints, or
     *  both. */
    struct SolidSyslogZephyrStreamTls
    {
        /** The security tags the credentials are registered under, in Zephyr's
         *  own type. Borrowed: the array must outlive the stream. Create
         *  refuses a block with SEC_TAG_TLS_INVALID among them. */
        const sec_tag_t* SecurityTags;
        size_t SecurityTagCount; /**< How many tags SecurityTags holds. */
        /** The certificates the peer may present, each as a fingerprint in the
         *  RFC 5425 section 4.2.2 form SolidSyslogTlsFingerprint.h describes.
         *  Borrowed and read at each Open. Create refuses a count with no
         *  list behind it, a NULL entry, and any fingerprint in a build
         *  without CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION. */
        const char* const * Fingerprints;
        size_t FingerprintCount; /**< How many fingerprints Fingerprints holds. */
        /** The name the peer's certificate must be for. Borrowed and read at
         *  each Open, so a name changed in place applies at the next
         *  connection. NULL declares no name: the certificate is checked
         *  against none, and Create says so. */
        const char* PeerHostname;
        /** false opts out of the name check, and PeerHostname is not read. */
        bool VerifyPeerName;
        /** Bumped by the integrator when a credential registered under a tag
         *  or the peer name changes at runtime. The sender polls it every
         *  Send and reconnects when it moves. Polled from the servicing
         *  thread, so it must be cheap and pure. NULL means nothing changes. */
        SolidSyslogStreamVersionFunction Version;
        void* VersionContext; /**< Passed to Version unchanged; NULL is fine. */
    };

    /** How long a SolidSyslogZephyrStream may wait on the collector, and
     *  whether it is a TLS stream. */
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

    /** Draw a stream from the pool; @p config may be NULL. An exhausted pool,
     *  or a TLS block Create refuses, falls back to the shared NullStream. A
     *  TLS block with neither tags nor fingerprints is one. */
    struct SolidSyslogStream* SolidSyslogZephyrStream_Create(const struct SolidSyslogZephyrStreamConfig* config);
    /** Release the pool slot and close the socket. */
    void SolidSyslogZephyrStream_Destroy(struct SolidSyslogStream * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRSTREAM_H */
