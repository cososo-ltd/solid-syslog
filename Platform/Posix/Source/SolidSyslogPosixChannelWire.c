/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannelWire.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"

enum
{
    WIRE_FACILITY_OFFSET = 1,
    WIRE_SEVERITY_OFFSET = 5,
    WIRE_LENGTHS_OFFSET = 9,
    WIRE_TEXT_COUNT = 5,
    WIRE_BITS_PER_BYTE = 8,
    WIRE_BYTE_MASK = 0xFF
};

static inline void PosixChannelWire_PutUint32(uint8_t* at, uint32_t value);
static inline void PosixChannelWire_PutUint16(uint8_t* at, size_t value);
static inline size_t PosixChannelWire_SmallerOf(size_t a, size_t b);
static inline uint32_t PosixChannelWire_GetUint32(const uint8_t* at);
static inline size_t PosixChannelWire_GetUint16(const uint8_t* at);

size_t SolidSyslogPosixChannelWire_Encode(const struct SolidSyslogRequest* request, uint8_t* datagram)
{
    const struct SolidSyslogRequestText* texts[WIRE_TEXT_COUNT] = {
        &request->MessageId,
        &request->AppName,
        &request->ProcessId,
        &request->Sd,
        &request->Msg,
    };
    size_t used = SOLIDSYSLOG_POSIX_CHANNEL_WIRE_HEADER_BYTES;

    datagram[0] = (uint8_t) SOLIDSYSLOG_POSIX_CHANNEL_WIRE_VERSION;
    PosixChannelWire_PutUint32(&datagram[WIRE_FACILITY_OFFSET], (uint32_t) request->Facility);
    PosixChannelWire_PutUint32(&datagram[WIRE_SEVERITY_OFFSET], (uint32_t) request->Severity);

    for (size_t i = 0U; i < (size_t) WIRE_TEXT_COUNT; i++)
    {
        size_t length = 0U;

        if (texts[i]->Bytes != NULL)
        {
            length = PosixChannelWire_SmallerOf(texts[i]->Length, (size_t) SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES - used);
            (void) memcpy(&datagram[used], texts[i]->Bytes, length);
        }
        PosixChannelWire_PutUint16(&datagram[(size_t) WIRE_LENGTHS_OFFSET + (i * sizeof(uint16_t))], length);
        used += length;
    }

    return used;
}

void SolidSyslogPosixChannelWire_Decode(const uint8_t* datagram, struct SolidSyslogRequest* request)
{
    struct SolidSyslogRequestText* texts[WIRE_TEXT_COUNT] = {
        &request->MessageId,
        &request->AppName,
        &request->ProcessId,
        &request->Sd,
        &request->Msg,
    };
    size_t used = SOLIDSYSLOG_POSIX_CHANNEL_WIRE_HEADER_BYTES;

    request->Facility = (enum SolidSyslogFacility) PosixChannelWire_GetUint32(&datagram[WIRE_FACILITY_OFFSET]);
    request->Severity = (enum SolidSyslogSeverity) PosixChannelWire_GetUint32(&datagram[WIRE_SEVERITY_OFFSET]);

    for (size_t i = 0U; i < (size_t) WIRE_TEXT_COUNT; i++)
    {
        texts[i]->Bytes = (const char*) &datagram[used];
        texts[i]->Length = PosixChannelWire_GetUint16(&datagram[(size_t) WIRE_LENGTHS_OFFSET + (i * sizeof(uint16_t))]);
        used += texts[i]->Length;
    }
}

static inline uint32_t PosixChannelWire_GetUint32(const uint8_t* at)
{
    uint32_t value = 0U;

    for (size_t i = 0U; i < sizeof(uint32_t); i++)
    {
        value |= ((uint32_t) at[i]) << (i * (size_t) WIRE_BITS_PER_BYTE);
    }

    return value;
}

static inline size_t PosixChannelWire_GetUint16(const uint8_t* at)
{
    return (size_t) at[0] | ((size_t) at[1] << (size_t) WIRE_BITS_PER_BYTE);
}

static inline void PosixChannelWire_PutUint32(uint8_t* at, uint32_t value)
{
    for (size_t i = 0U; i < sizeof(uint32_t); i++)
    {
        at[i] = (uint8_t) ((value >> (i * (size_t) WIRE_BITS_PER_BYTE)) & (uint32_t) WIRE_BYTE_MASK);
    }
}

/* A length is at most SOLIDSYSLOG_MAX_MESSAGE_SIZE, which fits. */
static inline void PosixChannelWire_PutUint16(uint8_t* at, size_t value)
{
    at[0] = (uint8_t) (value & (size_t) WIRE_BYTE_MASK);
    at[1] = (uint8_t) ((value >> (size_t) WIRE_BITS_PER_BYTE) & (size_t) WIRE_BYTE_MASK);
}

static inline size_t PosixChannelWire_SmallerOf(size_t a, size_t b)
{
    return (a < b) ? a : b;
}
