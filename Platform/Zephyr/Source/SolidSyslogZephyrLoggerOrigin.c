/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ORIGIN)

#include <stddef.h>

#include "SolidSyslogOriginSd.h"

static inline const char* ZephyrLoggerOrigin_TextOrOmitted(const char* text);

struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerOrigin_Create(void)
{
    const struct SolidSyslogOriginSdConfig config = {
        .Software = ZephyrLoggerOrigin_TextOrOmitted(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ORIGIN_SOFTWARE),
        .SwVersion = ZephyrLoggerOrigin_TextOrOmitted(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ORIGIN_SW_VERSION),
        .EnterpriseId = ZephyrLoggerOrigin_TextOrOmitted(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ORIGIN_ENTERPRISE_ID),
    };
    return SolidSyslogOriginSd_Create(&config);
}

void SolidSyslogZephyrLoggerOrigin_Destroy(struct SolidSyslogStructuredData* origin)
{
    SolidSyslogOriginSd_Destroy(origin);
}

/* An empty Kconfig string leaves the parameter out. */
static inline const char* ZephyrLoggerOrigin_TextOrOmitted(const char* text)
{
    return (text[0] != '\0') ? text : NULL;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_ORIGIN */
