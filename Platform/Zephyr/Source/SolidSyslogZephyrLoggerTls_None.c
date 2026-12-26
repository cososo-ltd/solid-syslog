/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stddef.h>

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS)

/* For a build whose Kconfig leaves TLS out. */
struct SolidSyslogSender* SolidSyslogZephyrLoggerTls_Create(struct SolidSyslogResolver* resolver)
{
    (void) resolver;
    return NULL;
}

void SolidSyslogZephyrLoggerTls_Destroy(void)
{
}

const char* SolidSyslogZephyrLoggerTls_GetKconfigPeerName(void)
{
    return "";
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS */
