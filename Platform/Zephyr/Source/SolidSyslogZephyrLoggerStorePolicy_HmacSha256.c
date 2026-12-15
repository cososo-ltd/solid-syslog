/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_HMAC_SHA256)

#include <psa/crypto.h>

#include "SolidSyslogZephyrHmacSha256Policy.h"

static struct SolidSyslogSecurityPolicy* ZephyrLoggerStorePolicy_Policy;

struct SolidSyslogSecurityPolicy* SolidSyslogZephyrLoggerStorePolicy_Create(void)
{
    const struct SolidSyslogZephyrHmacSha256PolicyConfig config = {
        .Key = (psa_key_id_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_KEY_ID,
    };
    ZephyrLoggerStorePolicy_Policy = SolidSyslogZephyrHmacSha256Policy_Create(&config);
    return ZephyrLoggerStorePolicy_Policy;
}

void SolidSyslogZephyrLoggerStorePolicy_Destroy(void)
{
    SolidSyslogZephyrHmacSha256Policy_Destroy(ZephyrLoggerStorePolicy_Policy);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_HMAC_SHA256 */
