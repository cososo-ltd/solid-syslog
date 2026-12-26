#ifndef BDD_TARGET_LOGGER_KEY_H
#define BDD_TARGET_LOGGER_KEY_H

#include <stdbool.h>

/* The key of the store's policy, which is the application's to provision.
 * One source file for a build whose Kconfig seals the store, and one for a
 * build that does not. */

/* Puts the key under the id Kconfig names where PSA does not already hold it.
 * From then the application answers the logger that its store is ready. */
void BddTargetLoggerKey_Provision(void);

/* `set key withheld` destroys the key and `set key available` imports it
 * again, for PSA has no way to withhold a key it holds. Answers whether the
 * setting was this one's and was applied. */
bool BddTargetLoggerKey_SetByName(const char* name, const char* value);

#endif /* BDD_TARGET_LOGGER_KEY_H */
