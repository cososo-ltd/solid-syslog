/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  UDP transport over a Zephyr socket, for a UdpSender.
 *
 *  What the datagram does through its vtable is the substance:
 *
 *  - Open takes no socket: the family it must be is the destination's,
 *    which the first send is the first call to see. It answers false only
 *    for a datagram that is already open.
 *  - SendTo writes the whole payload to the address it is handed, without
 *    waiting on the socket, and reports SENT, OVERSIZE where the stack
 *    answers ENOMEM or EMSGSIZE, or FAILED for every other refusal. The
 *    first send after Open takes a UDP socket in the family of that address,
 *    IPv4 or IPv6, and connects it. A socket the stack will not give fails
 *    the send and is asked for again on the next; a connect the stack
 *    refuses does not stop the send, and is tried again on the next.
 *  - MaxPayload over IPv4 answers the limit the config states. Where it
 *    states none it answers the MTU the stack reports for the connected
 *    socket, less the IPv4 and UDP headers, and the
 *    SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT tunable where the stack reports
 *    none. Over IPv6 it answers the MTU the stack reports less the IPv6 and
 *    UDP headers, and SolidSyslogUdpPayload_UnknownPath where the stack
 *    reports none; the limit the config states is an IPv4 payload and is
 *    not applied. Before the first send it answers as for IPv4.
 *  - While the socket is not connected MaxPayload answers zero in place of
 *    the tunable or SolidSyslogUdpPayload_UnknownPath, so a send that fails
 *    then is not read as oversize. A send the stack refused for size is the
 *    exception: it is answered as on a connected socket the stack reports no
 *    MTU for, so the record has a size to be trimmed to.
 *  - Close releases the socket, and Destroy closes one still open. A
 *    datagram opened again takes its socket in the family of the next
 *    destination it is handed. */
#ifndef SOLIDSYSLOGZEPHYRDATAGRAM_H
#define SOLIDSYSLOGZEPHYRDATAGRAM_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogUdpPayloadLimitFunction.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogDatagram;

    /** States the IPv4 payload the path carries, where the integrator knows
     *  it. A datagram sending over IPv6 does not read it. */
    struct SolidSyslogZephyrDatagramConfig
    {
        /** The payload limit in bytes; NULL, or an answer of zero, leaves the
         *  limit to the stack, and to the SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT
         *  tunable where the stack reports none for a connected socket. */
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
