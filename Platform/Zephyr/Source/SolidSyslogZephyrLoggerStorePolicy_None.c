/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stddef.h>

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_HMAC_SHA256) && \
    !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_AES_GCM)

/* No policy: the block store keeps its records as they are. */
struct SolidSyslogSecurityPolicy* SolidSyslogZephyrLoggerStorePolicy_Create(void)
{
    return NULL;
}

void SolidSyslogZephyrLoggerStorePolicy_Destroy(void)
{
}

#endif /* neither keyed policy */
