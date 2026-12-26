/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerErrors.h"

#include <stdint.h>

#include "SolidSyslogErrorName.h"

/* Indexed by the enum, so no name can shift; a code without one is NULL. */
const char* SolidSyslogZephyrLoggerErrors_Name(int32_t detail)
{
    static const char* const names[SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_MAX] = {
        [SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT] = "TRANSPORT_NOT_BUILT",
        [SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_STRUCTURED_DATA_MISSING] = "STRUCTURED_DATA_MISSING",
    };

    return SolidSyslogErrorName_Lookup(names, (int32_t) SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_MAX, detail);
}
