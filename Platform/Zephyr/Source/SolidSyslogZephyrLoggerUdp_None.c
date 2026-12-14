/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_UDP)

#include <stddef.h>

/* For a build whose Kconfig leaves UDP out. */
struct SolidSyslogSender* SolidSyslogZephyrLoggerUdp_Create(struct SolidSyslogResolver* resolver)
{
    (void) resolver;
    return NULL;
}

void SolidSyslogZephyrLoggerUdp_Destroy(void)
{
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_UDP */
