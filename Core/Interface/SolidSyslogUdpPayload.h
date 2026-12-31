/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  UDP payload sizing helpers: the usable payload for a given MTU and the
 *  UTF-8-safe trim used to fit a message into a datagram without splitting a
 *  codepoint. */
#ifndef SOLIDSYSLOGUDPPAYLOAD_H
#define SOLIDSYSLOGUDPPAYLOAD_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogUdpPayloadLimitFunction.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Largest UDP payload guaranteed to fit an unfragmented IPv6 datagram:
     *  IPv6 minimum MTU 1280 - 40-byte IPv6 header - 8-byte UDP header
     *  (RFC 8200 section 5). This is the derived figure for that MTU; a Datagram
     *  whose stack reports a path MTU answers SolidSyslogUdpPayload_UnknownPath
     *  for a path the stack gives no figure for. */
    enum
    {
        SOLIDSYSLOG_UDP_IPV6_SAFE_PAYLOAD = 1232
    };

    /** Usable UDP payload for an @p mtu, subtracting the IP header (40 for IPv6,
     *  20 for IPv4) and the 8-byte UDP header. */
    size_t SolidSyslogUdpPayload_FromMtu(size_t mtu, bool isIpv6);

    /** Largest message to send where the path MTU is not known: the size
     *  RFC 5426 section 3.2 calls the safest assumption for the family, 480 octets
     *  for IPv4 and 1180 for IPv6. A Datagram whose stack reports a path MTU
     *  answers this from MaxPayload for a path the stack gives no figure for;
     *  one whose stack cannot discover it answers SolidSyslogUdpPayload_Stated
     *  instead. */
    size_t SolidSyslogUdpPayload_UnknownPath(bool isIpv6);

    /** The IPv4 payload limit a Datagram answers where its stack cannot
     *  discover the path MTU: what @p limit states, or
     *  SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT where @p limit is NULL or answers
     *  zero. @p context is passed to @p limit unchanged. */
    size_t SolidSyslogUdpPayload_Stated(SolidSyslogUdpPayloadLimitFunction limit, void* context);

    /* Returns the largest length' <= length such that buffer[0..length' - 1]
     * ends on a UTF-8 codepoint boundary. Walks back over any partial
     * multi-byte sequence at the cut point. Assumes the bytes preceding the
     * cut form valid UTF-8, which the formatter guarantees. */
    size_t SolidSyslogUdpPayload_TrimToCodepointBoundary(const uint8_t* buffer, size_t length);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGUDPPAYLOAD_H */
