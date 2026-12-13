/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrSignalBufferErrors.h"

#include <stdint.h>

#include "SolidSyslogErrorName.h"

/* Indexed by the enum, so no name can shift; a code without one is NULL. */
const char* SolidSyslogZephyrSignalBufferErrors_Name(int32_t detail)
{
    static const char* const names[SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_MAX] = {
        [SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_POOL_EXHAUSTED] = "POOL_EXHAUSTED",
        [SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_UNKNOWN_DESTROY] = "UNKNOWN_DESTROY",
        [SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_NULL_INNER] = "NULL_INNER",
        [SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_NULL_SIGNAL] = "NULL_SIGNAL",
    };

    return SolidSyslogErrorName_Lookup(names, (int32_t) SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_ERROR_MAX, detail);
}
