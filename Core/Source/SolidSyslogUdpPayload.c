/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogUdpPayload.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogUtf8.h"

enum
{
    IPV4_HEADER_BYTES = 20U,
    IPV6_HEADER_BYTES = 40U,
    UDP_HEADER_BYTES = 8U,
    /* RFC 5426 section 3.2: the message sizes a receiver of each family must accept,
     * and the sizes it names as the safest assumption for a sender that does
     * not know the path MTU. Each leaves room for options or extension headers
     * inside the family's minimum MTU - 576 for IPv4, 1280 for IPv6. */
    IPV4_UNKNOWN_PATH_MESSAGE_BYTES = 480U,
    IPV6_UNKNOWN_PATH_MESSAGE_BYTES = 1180U
};

static inline size_t UdpPayload_FindLastCodepointStart(const uint8_t* buffer, size_t length);
static inline bool UdpPayload_LastCodepointExtendsPastCut(
    const uint8_t* buffer,
    size_t length,
    size_t lastCodepointStart
);
static inline size_t UdpPayload_ExpectedSequenceLength(uint8_t startByte);

size_t SolidSyslogUdpPayload_FromMtu(size_t mtu, bool isIpv6)
{
    size_t overhead = (isIpv6 ? (size_t) IPV6_HEADER_BYTES : (size_t) IPV4_HEADER_BYTES) + (size_t) UDP_HEADER_BYTES;
    size_t payload = 0U;
    if (mtu > overhead)
    {
        payload = mtu - overhead;
    }
    return payload;
}

size_t SolidSyslogUdpPayload_UnknownPath(bool isIpv6)
{
    return isIpv6 ? (size_t) IPV6_UNKNOWN_PATH_MESSAGE_BYTES : (size_t) IPV4_UNKNOWN_PATH_MESSAGE_BYTES;
}

size_t SolidSyslogUdpPayload_Stated(SolidSyslogUdpPayloadLimitFunction limit, void* context)
{
    size_t stated = 0U;
    if (limit != NULL)
    {
        stated = limit(context);
    }
    if (stated == 0U)
    {
        stated = (size_t) SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT;
    }
    return stated;
}

size_t SolidSyslogUdpPayload_TrimToCodepointBoundary(const uint8_t* buffer, size_t length)
{
    size_t trimmed = length;
    if (trimmed > 0U)
    {
        size_t lastCodepointStart = UdpPayload_FindLastCodepointStart(buffer, trimmed);
        if (UdpPayload_LastCodepointExtendsPastCut(buffer, trimmed, lastCodepointStart))
        {
            trimmed = lastCodepointStart;
        }
    }
    return trimmed;
}

static inline size_t UdpPayload_FindLastCodepointStart(const uint8_t* buffer, size_t length)
{
    size_t startIndex = length - 1U;
    while ((startIndex > 0U) && SolidSyslogUtf8_IsContinuationByte((char) buffer[startIndex]))
    {
        startIndex--;
    }
    return startIndex;
}

static inline bool UdpPayload_LastCodepointExtendsPastCut(
    const uint8_t* buffer,
    size_t length,
    size_t lastCodepointStart
)
{
    return (lastCodepointStart + UdpPayload_ExpectedSequenceLength(buffer[lastCodepointStart])) > length;
}

/* 11110xxx is the only remaining pattern - invalid bytes never reach here
 * because the formatter guarantees valid UTF-8 upstream. */
static inline size_t UdpPayload_ExpectedSequenceLength(uint8_t startByte)
{
    char b = (char) startByte;
    size_t length = 0U;
    if (SolidSyslogUtf8_IsAsciiByte(b))
    {
        length = 1U;
    }
    else if (SolidSyslogUtf8_IsTwoByteLead(b))
    {
        length = 2U;
    }
    else if (SolidSyslogUtf8_IsThreeByteLead(b))
    {
        length = 3U;
    }
    else
    {
        length = 4U;
    }
    return length;
}
