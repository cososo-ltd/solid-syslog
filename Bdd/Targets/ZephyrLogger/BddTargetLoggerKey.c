/* The key of the store's policy, as a persistent PSA key under the id Kconfig
 * names. It outlives a restart, so a run that starts on a flash image a
 * previous run left finds its key there.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerKey.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_HMAC_SHA256) || \
    defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_POLICY_AES_GCM)

#include <psa/crypto.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "BddTargetLoggerKeyAttributes.h"
#include "SolidSyslogZephyrLogger.h"

enum
{
    DEMO_KEY_SIZE = 32,
    DEMO_KEY_BITS = 256,
    DEMO_KEY_BYTE = 0x5A
};

/* What the application answers when the logger asks whether its store is
 * ready: not until the key has been looked for, and then whether it is held. */
static atomic_t storeIsReady = ATOMIC_INIT(0);

static bool IsHeld(void);
static void Import(void);

void BddTargetLoggerKey_Provision(void)
{
    (void) psa_crypto_init();
    if (!IsHeld())
    {
        Import();
    }
    (void) atomic_set(&storeIsReady, (atomic_val_t) IsHeld());
}

bool SolidSyslogZephyrLogger_IsStoreReady(void)
{
    return atomic_get(&storeIsReady) != 0;
}

static bool IsHeld(void)
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    bool isHeld = psa_get_key_attributes((psa_key_id_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_KEY_ID, &attributes) ==
                  PSA_SUCCESS;
    psa_reset_key_attributes(&attributes);
    return isHeld;
}

static void Import(void)
{
    uint8_t bytes[DEMO_KEY_SIZE];
    (void) memset(bytes, DEMO_KEY_BYTE, sizeof(bytes));
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_lifetime(&attributes, PSA_KEY_LIFETIME_PERSISTENT);
    psa_set_key_id(&attributes, (psa_key_id_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_KEY_ID);
    psa_set_key_bits(&attributes, DEMO_KEY_BITS);
    BddTargetLoggerKey_SetPolicyAttributes(&attributes);

    psa_key_id_t imported = PSA_KEY_ID_NULL;
    psa_status_t status = psa_import_key(&attributes, bytes, sizeof(bytes), &imported);
    if (status != PSA_SUCCESS)
    {
        (void) fprintf(stderr, "key: PSA did not import the key, status %d\n", (int) status);
    }
}

/* The service thread seals and opens under this key, and the console's
 * thread outranks it. So the console's thread first drops below it, which
 * lets a PSA call of the service thread's finish, and then makes the change
 * with the scheduler locked, so that none starts part-way through. */
bool BddTargetLoggerKey_SetByName(const char* name, const char* value)
{
    bool applied = false;
    if (strcmp(name, "key") == 0)
    {
        int priority = k_thread_priority_get(k_current_get());
        k_thread_priority_set(k_current_get(), K_LOWEST_APPLICATION_THREAD_PRIO);
        k_sched_lock();
        if (strcmp(value, "withheld") == 0)
        {
            (void) psa_destroy_key((psa_key_id_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_KEY_ID);
            applied = true;
        }
        else if (strcmp(value, "available") == 0)
        {
            if (!IsHeld())
            {
                Import();
            }
            applied = true;
        }
        else
        {
            /* Neither state of the key. */
        }
        k_sched_unlock();
        k_thread_priority_set(k_current_get(), priority);
    }
    return applied;
}

#endif /* a keyed policy */
