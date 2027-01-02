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
 *   bytes 9-12     the requests the caller could not send since the last
 *                  one it did, likewise
 *   bytes 13-22    the lengths of MSGID, APP-NAME, PROCID, the structured
 *                  data and MSG, two bytes each, least significant first
 *   bytes 23-      the texts, in that order
 *
 * The texts are cut to what one record can hold, last text first. */
#ifndef SOLIDSYSLOGPOSIXCHANNELWIRE_H
#define SOLIDSYSLOGPOSIXCHANNELWIRE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogTunables.h"

struct SolidSyslogRequest;

enum
{
    SOLIDSYSLOG_POSIX_CHANNEL_WIRE_VERSION = 1,
    SOLIDSYSLOG_POSIX_CHANNEL_WIRE_HEADER_BYTES = 23,
    SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES =
        (size_t) SOLIDSYSLOG_POSIX_CHANNEL_WIRE_HEADER_BYTES + SOLIDSYSLOG_MAX_MESSAGE_SIZE
};

/* Writes the request and the count of those lost before it into datagram,
 * which holds SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES, and returns the bytes
 * written. */
size_t SolidSyslogPosixChannelWire_Encode(const struct SolidSyslogRequest* request, uint32_t lost, uint8_t* datagram);

/* Makes request from the length bytes of datagram, and its texts point into
 * them; lost is the count of requests the caller could not send before it.
 * False where they are not a request this version wrote, with fault saying
 * why; request and lost are then not to be used. */
bool SolidSyslogPosixChannelWire_Decode(
    const uint8_t* datagram,
    size_t length,
    struct SolidSyslogRequest* request,
    uint32_t* lost,
    enum SolidSyslogChannelErrors* fault
);

#endif /* SOLIDSYSLOGPOSIXCHANNELWIRE_H */
