/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  UDP transport over a Zephyr socket, for a UdpSender.
 *
 *  What the datagram does through its vtable is the substance:
 *
 *  - Open takes an IPv4 UDP socket from the stack, and answers false if the
 *    stack will not give one.
 *  - SendTo writes the whole payload to the address it is handed, without
 *    waiting on the socket, and reports SENT, OVERSIZE where the stack
 *    answers ENOMEM or EMSGSIZE, or FAILED for every other refusal. The
 *    first send after Open connects the socket to that address; a connect
 *    the stack refuses does not stop the send, and is tried again on the
 *    next.
 *  - MaxPayload answers the limit the config states. Where it states none
 *    it answers the MTU the stack reports for the connected socket, less
 *    the IPv4 and UDP headers, and the SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT
 *    tunable where the stack reports none.
 *  - Close releases the socket, and Destroy closes one still open. */
#ifndef SOLIDSYSLOGZEPHYRDATAGRAM_H
#define SOLIDSYSLOGZEPHYRDATAGRAM_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogUdpPayloadLimitFunction.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogDatagram;

    /** States the IPv4 payload the path carries, where the integrator knows it. */
    struct SolidSyslogZephyrDatagramConfig
    {
        /** The payload limit in bytes; NULL, or an answer of zero, leaves the
         *  limit to the stack, and to the SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT
         *  tunable where the stack reports none. */
        SolidSyslogUdpPayloadLimitFunction GetPayloadLimit;
        void* PayloadLimitContext; /**< Passed back to GetPayloadLimit unchanged; NULL is fine. */
    };

    /** Draw a datagram from the pool; @p config may be NULL. An exhausted pool
     *  falls back to the shared NullDatagram, whose SendTo reports SENT so
     *  undeliverables are dropped rather than backing up the Store. */
    struct SolidSyslogDatagram* SolidSyslogZephyrDatagram_Create(const struct SolidSyslogZephyrDatagramConfig* config);
    /** Release the pool slot and close the socket. */
    void SolidSyslogZephyrDatagram_Destroy(struct SolidSyslogDatagram * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRDATAGRAM_H */
