/* The key of the store's policy, in a build whose store has none.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerKey.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_HMAC_SHA256) && \
    !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_AES_GCM)

void BddTargetLoggerKey_Provision(void)
{
}

bool BddTargetLoggerKey_SetByName(const char* name, const char* value)
{
    (void) name;
    (void) value;
    return false;
}

#endif /* neither keyed policy */
