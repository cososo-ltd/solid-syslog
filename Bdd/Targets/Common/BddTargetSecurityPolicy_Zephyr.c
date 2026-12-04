/* The at-rest policies over the Zephyr pack, under the demo key imported into
   PSA. PSA has no way to withhold a key it holds, so `set key withheld` has
   the key destroyed and `set key available` has it imported again. Both
   happen on the task that seals and opens, ahead of the pack's policy, so
   that the key does not change under a PSA call. */
#include "BddTargetSecurityPolicy.h"

#include <psa/crypto.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "BddTargetKey.h"
#include "BddTargetStoreSettings.h"
#include "SolidSyslogCrc16Policy.h"
#include "SolidSyslogNullSecurityPolicy.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogZephyrAesGcmPolicy.h"
#include "SolidSyslogZephyrHmacSha256Policy.h"

enum
{
    DEMO_KEY_SIZE = 32,
    DEMO_KEY_BITS = 256
};

/* Latched at create so destroy answers what was built, not whatever
   `set security-policy` may name afterwards. */
static enum BddTargetSecurityPolicy installed = BDD_TARGET_SECURITY_POLICY_CRC16;
static struct SolidSyslogSecurityPolicy* packPolicy;
static struct SolidSyslogSecurityPolicy keyFollowingPolicy;
static psa_key_id_t key = PSA_KEY_ID_NULL;
static bool keyIsHeld;

static bool IsKeyed(enum BddTargetSecurityPolicy policy);
static struct SolidSyslogSecurityPolicy* CreateKeyed(void);
static void FollowTheKey(void);
static void ImportKey(const uint8_t* bytes, size_t length);
static void DestroyKey(void);
static bool SealRecord(struct SolidSyslogSecurityPolicy* base, const struct SolidSyslogSecurityRecord* record);
static enum SolidSyslogSecurityPolicyOpenResult OpenRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
);

struct SolidSyslogSecurityPolicy* BddTargetSecurityPolicy_Create(void)
{
    struct SolidSyslogSecurityPolicy* policy = NULL;
    installed = BddTargetStoreSettings_SecurityPolicy();
    if (IsKeyed(installed))
    {
        policy = CreateKeyed();
    }
    else if (installed == BDD_TARGET_SECURITY_POLICY_NULL)
    {
        policy = SolidSyslogNullSecurityPolicy_Get();
    }
    else
    {
        policy = SolidSyslogCrc16Policy_Create();
    }
    return policy;
}

void BddTargetSecurityPolicy_Destroy(struct SolidSyslogSecurityPolicy* policy)
{
    (void) policy;
    if (installed == BDD_TARGET_SECURITY_POLICY_HMAC_SHA256)
    {
        SolidSyslogZephyrHmacSha256Policy_Destroy(packPolicy);
    }
    else if (installed == BDD_TARGET_SECURITY_POLICY_AES_256_GCM)
    {
        SolidSyslogZephyrAesGcmPolicy_Destroy(packPolicy);
    }
    else if (installed == BDD_TARGET_SECURITY_POLICY_CRC16)
    {
        SolidSyslogCrc16Policy_Destroy();
    }
    else
    {
        /* The shared NullSecurityPolicy is immutable - nothing to free. */
    }
    if (keyIsHeld)
    {
        DestroyKey();
    }
    key = PSA_KEY_ID_NULL;
}

static bool IsKeyed(enum BddTargetSecurityPolicy policy)
{
    return (policy == BDD_TARGET_SECURITY_POLICY_HMAC_SHA256) || (policy == BDD_TARGET_SECURITY_POLICY_AES_256_GCM);
}

/* The pack's policy takes the id PSA gave the key, so the key is imported
   first. A key withheld from the start is destroyed again by the first seal
   or open. */
static struct SolidSyslogSecurityPolicy* CreateKeyed(void)
{
    uint8_t bytes[DEMO_KEY_SIZE] = {0};
    size_t length = 0;
    (void) BddTargetKey_Get(NULL, bytes, sizeof bytes, &length);
    ImportKey(bytes, sizeof bytes);
    if (installed == BDD_TARGET_SECURITY_POLICY_HMAC_SHA256)
    {
        const struct SolidSyslogZephyrHmacSha256PolicyConfig hmacConfig = {key};
        packPolicy = SolidSyslogZephyrHmacSha256Policy_Create(&hmacConfig);
    }
    else
    {
        const struct SolidSyslogZephyrAesGcmPolicyConfig aesConfig = {key};
        packPolicy = SolidSyslogZephyrAesGcmPolicy_Create(&aesConfig);
    }
    keyFollowingPolicy.TrailerSize = packPolicy->TrailerSize;
    keyFollowingPolicy.SealRecord = SealRecord;
    keyFollowingPolicy.OpenRecord = OpenRecord;
    return &keyFollowingPolicy;
}

/* PSA gives a key that is imported again the id of the one destroyed, as long
   as no other key was made between the two. One that comes back under another
   id is said on stderr, where the harness reads the target's errors. */
static void ImportKey(const uint8_t* bytes, size_t length)
{
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_bits(&attributes, DEMO_KEY_BITS);
    if (installed == BDD_TARGET_SECURITY_POLICY_HMAC_SHA256)
    {
        psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
        psa_set_key_algorithm(&attributes, PSA_ALG_HMAC(PSA_ALG_SHA_256));
        psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE | PSA_KEY_USAGE_VERIFY_MESSAGE);
    }
    else
    {
        psa_set_key_type(&attributes, PSA_KEY_TYPE_AES);
        psa_set_key_algorithm(&attributes, PSA_ALG_GCM);
        psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);
    }

    psa_key_id_t imported = PSA_KEY_ID_NULL;
    psa_status_t status = psa_import_key(&attributes, bytes, length, &imported);
    if (status != PSA_SUCCESS)
    {
        fprintf(stderr, "security-policy: PSA did not import the key, status %d\n", (int) status);
    }
    else if ((key != PSA_KEY_ID_NULL) && (imported != key))
    {
        fputs("security-policy: PSA gave the key a new id, which the policy does not hold\n", stderr);
    }
    else
    {
        key = imported;
        keyIsHeld = true;
    }
}

static void DestroyKey(void)
{
    (void) psa_destroy_key(key);
    keyIsHeld = false;
}

static bool SealRecord(struct SolidSyslogSecurityPolicy* base, const struct SolidSyslogSecurityRecord* record)
{
    (void) base;
    FollowTheKey();
    return packPolicy->SealRecord(packPolicy, record);
}

static void FollowTheKey(void)
{
    uint8_t bytes[DEMO_KEY_SIZE] = {0};
    size_t length = 0;
    bool isAvailable = BddTargetKey_Get(NULL, bytes, sizeof bytes, &length);
    if (isAvailable && !keyIsHeld)
    {
        ImportKey(bytes, length);
    }
    else if (!isAvailable && keyIsHeld)
    {
        DestroyKey();
    }
    else
    {
        /* PSA holds the key exactly when the harness has it available. */
    }
}

static enum SolidSyslogSecurityPolicyOpenResult OpenRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
)
{
    (void) base;
    FollowTheKey();
    return packPolicy->OpenRecord(packPolicy, record);
}
