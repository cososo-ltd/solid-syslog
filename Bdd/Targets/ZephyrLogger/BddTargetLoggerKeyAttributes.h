#ifndef BDD_TARGET_LOGGER_KEY_ATTRIBUTES_H
#define BDD_TARGET_LOGGER_KEY_ATTRIBUTES_H

#include <psa/crypto.h>

/* What the key has to be for the policy Kconfig chose: one source file for
 * each keyed policy. */
void BddTargetLoggerKey_SetPolicyAttributes(psa_key_attributes_t* attributes);

#endif /* BDD_TARGET_LOGGER_KEY_ATTRIBUTES_H */
