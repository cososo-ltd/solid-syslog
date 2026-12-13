/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogChannelErrors.h"

#include <stdint.h>

#include "SolidSyslogErrorName.h"

/* Indexed by the enum, so no name can shift; a code without one is NULL. */
const char* SolidSyslogChannelErrors_Name(int32_t detail)
{
    static const char* const names[SOLIDSYSLOG_CHANNEL_ERROR_MAX] = {
        [SOLIDSYSLOG_CHANNEL_ERROR_POOL_EXHAUSTED] = "POOL_EXHAUSTED",
        [SOLIDSYSLOG_CHANNEL_ERROR_UNKNOWN_DESTROY] = "UNKNOWN_DESTROY",
        [SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_CONFIG] = "CREATE_NULL_CONFIG",
        [SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_LOGGER] = "CREATE_NULL_LOGGER",
        [SOLIDSYSLOG_CHANNEL_ERROR_CREATE_NULL_SOCKET_PATH] = "CREATE_NULL_SOCKET_PATH",
        [SOLIDSYSLOG_CHANNEL_ERROR_CREATE_SOCKET_PATH_TOO_LONG] = "CREATE_SOCKET_PATH_TOO_LONG",
        [SOLIDSYSLOG_CHANNEL_ERROR_SOCKET_FAILED] = "SOCKET_FAILED",
        [SOLIDSYSLOG_CHANNEL_ERROR_SET_MODE_FAILED] = "SET_MODE_FAILED",
        [SOLIDSYSLOG_CHANNEL_ERROR_REMOVE_FAILED] = "REMOVE_FAILED",
        [SOLIDSYSLOG_CHANNEL_ERROR_BIND_FAILED] = "BIND_FAILED",
    };

    return SolidSyslogErrorName_Lookup(names, (int32_t) SOLIDSYSLOG_CHANNEL_ERROR_MAX, detail);
}
