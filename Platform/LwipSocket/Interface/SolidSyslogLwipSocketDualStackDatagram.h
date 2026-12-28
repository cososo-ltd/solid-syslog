/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  UDP transport over an lwIP Sockets API socket, to a destination of either
 *  address family, for a UdpSender.
 *
 *  What the datagram does through its vtable is the substance:
 *
 *  - Open takes no socket. The sender opens its datagram before it resolves
 *    its destination, so the family the socket must be is not yet known.
 *  - SendTo takes a UDP socket at the first send, in the family of the address
 *    it is handed, and keeps it until Close. It writes the whole payload to
 *    that address and reports SENT, OVERSIZE where the stack says the datagram
 *    is too long for one message, or FAILED for every other refusal. A socket
 *    the stack will not give is a FAILED send, and the next send tries again.
 *  - MaxPayload answers the limit the config states for the family being sent
 *    to: lwIP's sockets layer exposes no path MTU to read back, for either
 *    family. Before the first send it answers the IPv4 limit.
 *  - Close releases the socket, and Destroy closes one still held. A datagram
 *    opened again takes its socket in the family of its new destination.
 *
 *  Needs an lwIP built with LWIP_SOCKET, LWIP_UDP and LWIP_IPV6. Asking for
 *  the class without them is a link error. */
#ifndef SOLIDSYSLOGLWIPSOCKETDUALSTACKDATAGRAM_H
#define SOLIDSYSLOGLWIPSOCKETDUALSTACKDATAGRAM_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogUdpPayloadLimitFunction.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogDatagram;

    /** States what only the integrator can know: the payload the path carries
     *  in each family, which this stack cannot discover. */
    struct SolidSyslogLwipSocketDualStackDatagramConfig
    {
        /** The IPv4 payload limit in bytes; NULL, or an answer of zero, uses
         *  the SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT tunable. */
        SolidSyslogUdpPayloadLimitFunction GetIpv4PayloadLimit;
        void* Ipv4PayloadLimitContext; /**< Passed back to GetIpv4PayloadLimit unchanged; NULL is fine. */
        /** The IPv6 payload limit in bytes; NULL, or an answer of zero, uses
         *  what SolidSyslogUdpPayload_UnknownPath answers for IPv6. */
        SolidSyslogUdpPayloadLimitFunction GetIpv6PayloadLimit;
        void* Ipv6PayloadLimitContext; /**< Passed back to GetIpv6PayloadLimit unchanged; NULL is fine. */
    };

    /** Draw a datagram from the pool; @p config may be NULL. An exhausted pool
     *  falls back to the shared NullDatagram, whose SendTo reports SENT so
     *  undeliverables are dropped rather than backing up the Store. */
    struct SolidSyslogDatagram* SolidSyslogLwipSocketDualStackDatagram_Create(
        const struct SolidSyslogLwipSocketDualStackDatagramConfig* config
    );
    /** Release the pool slot and close the socket. */
    void SolidSyslogLwipSocketDualStackDatagram_Destroy(struct SolidSyslogDatagram * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGLWIPSOCKETDUALSTACKDATAGRAM_H */
