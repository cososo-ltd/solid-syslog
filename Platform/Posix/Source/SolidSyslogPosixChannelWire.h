/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* A request as one datagram between a PosixChannel and its receiver. Both
 * ends are built from one release of the library; the version lets a
 * receiver refuse a datagram from another.
 *
 *   byte  0        version
 *   bytes 1-4      facility, least significant byte first
 *   bytes 5-8      severity, likewise
 *   bytes 9-18     the lengths of MSGID, APP-NAME, PROCID, the structured
 *                  data and MSG, two bytes each, least significant first
 *   bytes 19-      the texts, in that order
 *
 * The texts are cut to what one record can hold, last text first. */
#ifndef SOLIDSYSLOGPOSIXCHANNELWIRE_H
#define SOLIDSYSLOGPOSIXCHANNELWIRE_H

#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogTunables.h"

struct SolidSyslogRequest;

enum
{
    SOLIDSYSLOG_POSIX_CHANNEL_WIRE_VERSION = 1,
    SOLIDSYSLOG_POSIX_CHANNEL_WIRE_HEADER_BYTES = 19,
    SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES = SOLIDSYSLOG_POSIX_CHANNEL_WIRE_HEADER_BYTES + SOLIDSYSLOG_MAX_MESSAGE_SIZE
};

/* Writes the request into datagram, which holds
 * SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES, and returns the bytes written. */
size_t SolidSyslogPosixChannelWire_Encode(const struct SolidSyslogRequest* request, uint8_t* datagram);

/* Makes request from datagram. Its texts point into datagram. */
void SolidSyslogPosixChannelWire_Decode(const uint8_t* datagram, struct SolidSyslogRequest* request);

#endif /* SOLIDSYSLOGPOSIXCHANNELWIRE_H */
