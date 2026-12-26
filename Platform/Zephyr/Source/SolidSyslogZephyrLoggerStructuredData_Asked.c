/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrLoggerApplication.h"
#include "SolidSyslogZephyrLoggerErrors.h"

/* This file builds to nothing unless Kconfig has the application add
 * structured data of its own. */
#if defined(CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT) && (CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT > 0)

/* For a build whose application adds structured data of its own. The logger
 * skips a NULL, so an element the application does not answer with is left
 * out of each record. */
void SolidSyslogZephyrLoggerStructuredData_Get(struct SolidSyslogStructuredData** elements)
{
    for (size_t index = 0U; index < (size_t) CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT; index++)
    {
        elements[index] = SolidSyslogZephyrLogger_GetStructuredData(index);
        if (elements[index] == NULL)
        {
            SolidSyslog_Error(
                SOLIDSYSLOG_SEVERITY_ERROR,
                &SolidSyslogZephyrLoggerErrorSource,
                SOLIDSYSLOG_CAT_BAD_CONFIG,
                (int32_t) SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_STRUCTURED_DATA_MISSING
            );
        }
    }
}

#endif /* CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT > 0 */
