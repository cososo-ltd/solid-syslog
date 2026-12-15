/* The key HMAC-SHA256 seals under.
 * Target build only, so not host-tested: the BDD run covers it. */
#include <zephyr/kernel.h>

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_HMAC_SHA256)

#include "BddTargetLoggerKeyAttributes.h"

void BddTargetLoggerKey_SetPolicyAttributes(psa_key_attributes_t* attributes)
{
    psa_set_key_type(attributes, PSA_KEY_TYPE_HMAC);
    psa_set_key_algorithm(attributes, PSA_ALG_HMAC(PSA_ALG_SHA_256));
    psa_set_key_usage_flags(attributes, PSA_KEY_USAGE_SIGN_MESSAGE | PSA_KEY_USAGE_VERIFY_MESSAGE);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_HMAC_SHA256 */
