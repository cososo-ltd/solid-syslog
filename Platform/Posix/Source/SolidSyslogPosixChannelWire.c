/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixChannelWire.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogRequest.h"

enum
{
    WIRE_FACILITY_OFFSET = 1,
    WIRE_SEVERITY_OFFSET = 5,
    WIRE_LOST_OFFSET = 9,
    WIRE_LENGTHS_OFFSET = 13,
    WIRE_TEXT_COUNT = 5,
    WIRE_BITS_PER_BYTE = 8,
    WIRE_BYTE_MASK = 0xFF
};

static inline void PosixChannelWire_PutUint32(uint8_t* at, uint32_t value);
static inline void PosixChannelWire_PutUint16(uint8_t* at, size_t value);
static inline size_t PosixChannelWire_SmallerOf(size_t a, size_t b);
static bool PosixChannelWire_DecodeTexts(const uint8_t* datagram, size_t length, struct SolidSyslogRequest* request);
static inline uint32_t PosixChannelWire_GetUint32(const uint8_t* at);
static inline size_t PosixChannelWire_GetUint16(const uint8_t* at);

size_t SolidSyslogPosixChannelWire_Encode(const struct SolidSyslogRequest* request, uint32_t lost, uint8_t* datagram)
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
    PosixChannelWire_PutUint32(&datagram[WIRE_LOST_OFFSET], lost);

    for (size_t i = 0U; i < (size_t) WIRE_TEXT_COUNT; i++)
    {
        size_t length = 0U;

        if (texts[i]->Bytes != NULL)
        {
            length =
                PosixChannelWire_SmallerOf(texts[i]->Length, (size_t) SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES - used);
            (void) memcpy(&datagram[used], texts[i]->Bytes, length);
        }
        PosixChannelWire_PutUint16(&datagram[(size_t) WIRE_LENGTHS_OFFSET + (i * sizeof(uint16_t))], length);
        used += length;
    }

    return used;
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

bool SolidSyslogPosixChannelWire_Decode(
    const uint8_t* datagram,
    size_t length,
    struct SolidSyslogRequest* request,
    uint32_t* lost,
    enum SolidSyslogChannelErrors* fault
)
{
    bool ok = false;

    if (length < (size_t) SOLIDSYSLOG_POSIX_CHANNEL_WIRE_HEADER_BYTES)
    {
        *fault = SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TOO_SHORT;
    }
    else if (datagram[0] != (uint8_t) SOLIDSYSLOG_POSIX_CHANNEL_WIRE_VERSION)
    {
        *fault = SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_VERSION_UNKNOWN;
    }
    else if (!PosixChannelWire_DecodeTexts(datagram, length, request))
    {
        *fault = SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TEXT_PAST_END;
    }
    else
    {
        request->Facility = (enum SolidSyslogFacility) PosixChannelWire_GetUint32(&datagram[WIRE_FACILITY_OFFSET]);
        request->Severity = (enum SolidSyslogSeverity) PosixChannelWire_GetUint32(&datagram[WIRE_SEVERITY_OFFSET]);
        *lost = PosixChannelWire_GetUint32(&datagram[WIRE_LOST_OFFSET]);
        ok = true;
    }

    return ok;
}

/* Each text is checked against what is left of the datagram before the next
 * is placed, so no length is trusted further than the bytes received. */
static bool PosixChannelWire_DecodeTexts(const uint8_t* datagram, size_t length, struct SolidSyslogRequest* request)
{
    struct SolidSyslogRequestText* texts[WIRE_TEXT_COUNT] = {
        &request->MessageId,
        &request->AppName,
        &request->ProcessId,
        &request->Sd,
        &request->Msg,
    };
    size_t used = SOLIDSYSLOG_POSIX_CHANNEL_WIRE_HEADER_BYTES;
    bool ok = true;

    for (size_t i = 0U; (i < (size_t) WIRE_TEXT_COUNT) && ok; i++)
    {
        size_t textLength =
            PosixChannelWire_GetUint16(&datagram[(size_t) WIRE_LENGTHS_OFFSET + (i * sizeof(uint16_t))]);

        ok = (textLength <= (length - used));
        if (ok)
        {
            texts[i]->Bytes = (const char*) &datagram[used];
            texts[i]->Length = textLength;
            used += textLength;
        }
    }

    return ok;
}

static inline uint32_t PosixChannelWire_GetUint32(const uint8_t* at)
{
    uint32_t value = 0U;

    for (size_t i = 0U; i < sizeof(uint32_t); i++)
    {
        value |= (uint32_t) (((uint32_t) at[i]) << (i * (size_t) WIRE_BITS_PER_BYTE));
    }

    return value;
}

static inline size_t PosixChannelWire_GetUint16(const uint8_t* at)
{
    return (size_t) at[0] | ((size_t) at[1] << (size_t) WIRE_BITS_PER_BYTE);
}
