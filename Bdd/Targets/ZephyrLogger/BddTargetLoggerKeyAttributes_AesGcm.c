/* The key AES-256-GCM seals under.
 * Target build only, so not host-tested: the BDD run covers it. */
#include <zephyr/kernel.h>

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_AES_GCM)

#include "BddTargetLoggerKeyAttributes.h"

void BddTargetLoggerKey_SetPolicyAttributes(psa_key_attributes_t* attributes)
{
    psa_set_key_type(attributes, PSA_KEY_TYPE_AES);
    psa_set_key_algorithm(attributes, PSA_ALG_GCM);
    psa_set_key_usage_flags(attributes, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_AES_GCM */
