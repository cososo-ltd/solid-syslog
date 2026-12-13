/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Portable detail codes for the Channel role, shared by every backend that fills it. */
#ifndef SOLIDSYSLOGCHANNELERRORS_H
#define SOLIDSYSLOGCHANNELERRORS_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Detail codes a Channel role implementation reports through
     *  event->Detail, shared by every backend whichever platform provides it. A
     *  handler that matches on these reacts to a fault identically whichever
     *  backend produced it, and keeps working when the backend is swapped.
     *
     *  event->Source still names the backend that spoke, for diagnosis. Which of
     *  these codes a given backend can raise is a property of that backend and is
     *  stated on its own page; a code it never raises is simply one a handler
     *  never sees. */
    enum SolidSyslogChannelErrors
    {
        SOLIDSYSLOG_CHANNEL_ERROR_POOL_EXHAUSTED,
        SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_CONFIG,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_LOGGER,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_SOCKET_PATH,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_TOO_LONG,
        SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_NOT_A_SOCKET,
        SOLIDSYSLOG_CHANNEL_ERROR_SOCKET_FAILED,
        SOLIDSYSLOG_CHANNEL_ERROR_SET_MODE_FAILED,
        SOLIDSYSLOG_CHANNEL_ERROR_REMOVE_FAILED,
        SOLIDSYSLOG_CHANNEL_ERROR_BIND_FAILED,
        SOLIDSYSLOG_CHANNEL_ERROR_RECEIVE_FAILED,
        SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TOO_SHORT,
        SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_VERSION_UNKNOWN,
        SOLIDSYSLOG_CHANNEL_ERROR_REQUEST_TEXT_PAST_END,
        SOLIDSYSLOG_CHANNEL_ERROR_REQUESTS_NOT_SENT,
        SOLIDSYSLOG_CHANNEL_ERROR_MAX /**< One past the last code; never emitted. Bounds the range for iteration. */
    };

    /** The detail's name, read beside the category's: CREATE_NULL_LOGGER for
     *  SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_LOGGER. NULL for a code outside the enum. */
    const char* SolidSyslogChannelErrors_Name(int32_t detail);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGCHANNELERRORS_H */
