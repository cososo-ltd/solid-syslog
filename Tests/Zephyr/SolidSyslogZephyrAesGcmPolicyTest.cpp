#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cstring>

#include "ErrorHandlerFake.h"
#include "SolidSyslogAesGcmPolicyErrors.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSecurityPolicyCategories.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAesGcmPolicy.h"
#include "SolidSyslogZephyrAesGcmPolicyErrors.h"
#include "ZephyrPsaFake.h"

#include <psa/crypto.h>

// clang-format off
TEST_GROUP(SolidSyslogZephyrAesGcmPolicy)
{
    struct SolidSyslogZephyrAesGcmPolicyConfig config = {0x5678};
    struct SolidSyslogSecurityPolicy* policy = nullptr;
    uint8_t content[6] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60};
    uint8_t trailer[28] = {};
    struct SolidSyslogSecurityRecord record = {content, sizeof content, 2, trailer};

    void setup() override
    {
        ZephyrPsaFake_Reset();
        policy = SolidSyslogZephyrAesGcmPolicy_Create(&config);
    }

    void teardown() override
    {
        SolidSyslogZephyrAesGcmPolicy_Destroy(policy);
    }
};

// clang-format on

TEST(SolidSyslogZephyrAesGcmPolicy, TrailerSizeIsTwentyEight)
{
    LONGS_EQUAL(28, policy->TrailerSize);
}

TEST(SolidSyslogZephyrAesGcmPolicy, SealDrawsATwelveByteNonceFromPsaIntoTheTrailer)
{
    policy->SealRecord(policy, &record);

    CALLED_FAKE(ZephyrPsaFake_GenerateRandom, ONCE);
    POINTERS_EQUAL(trailer, ZephyrPsaFake_LastGenerateRandomOutput());
    LONGS_EQUAL(12, ZephyrPsaFake_LastGenerateRandomSize());
}

TEST(SolidSyslogZephyrAesGcmPolicy, SealEncryptsTheBodyUnderTheKeyWithTheHeaderAsAssociatedData)
{
    const uint8_t body[] = {0x30, 0x40, 0x50, 0x60};
    const uint8_t nonce[12] = {
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE,
        ZEPHYR_PSA_FAKE_RANDOM_BYTE
    };

    CHECK_TRUE(policy->SealRecord(policy, &record));

    CALLED_FAKE(ZephyrPsaFake_AeadEncrypt, ONCE);
    const struct ZephyrPsaFakeAeadCall* call = ZephyrPsaFake_LastAeadEncrypt();
    LONGS_EQUAL(0x5678, call->Key);
    LONGS_EQUAL(PSA_ALG_GCM, call->Algorithm);
    LONGS_EQUAL(sizeof nonce, call->NonceLength);
    MEMCMP_EQUAL(nonce, call->Nonce, sizeof nonce);
    POINTERS_EQUAL(content, call->AdditionalData);
    LONGS_EQUAL(2, call->AdditionalDataLength);
    LONGS_EQUAL(sizeof body, call->InputLength);
    MEMCMP_EQUAL(body, call->Input, sizeof body);
    CHECK_FALSE(call->InputAndOutputOverlap);
}

TEST(SolidSyslogZephyrAesGcmPolicy, SealLeavesTheCiphertextOverTheBodyAndTheTagAfterTheNonce)
{
    const uint8_t sealed[] = {0x10, 0x20, 0x30 ^ 0xFF, 0x40 ^ 0xFF, 0x50 ^ 0xFF, 0x60 ^ 0xFF};
    uint8_t expectedTrailer[28];
    memset(expectedTrailer, ZEPHYR_PSA_FAKE_RANDOM_BYTE, 12);
    memset(&expectedTrailer[12], ZEPHYR_PSA_FAKE_TAG_BYTE, 16);

    policy->SealRecord(policy, &record);

    MEMCMP_EQUAL(sealed, content, sizeof sealed);
    MEMCMP_EQUAL(expectedTrailer, trailer, sizeof expectedTrailer);
}

TEST(SolidSyslogZephyrAesGcmPolicy, SealHoldsABodyOfTheLargestMessage)
{
    static uint8_t largest[2 + SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    record = {largest, sizeof largest, 2, trailer};

    CHECK_TRUE(policy->SealRecord(policy, &record));

    LONGS_EQUAL(SOLIDSYSLOG_MAX_MESSAGE_SIZE + 16, ZephyrPsaFake_LastAeadEncrypt()->OutputSize);
}

// Asserts the policy raised exactly this fault, with PSA's status behind it.
#define CHECK_FAULT_REPORTED(category, code, status) \
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(      \
        SOLIDSYSLOG_SEVERITY_ERROR,                  \
        &SolidSyslogZephyrAesGcmPolicyErrorSource,   \
        category,                                    \
        code,                                        \
        status                                       \
    )

TEST(SolidSyslogZephyrAesGcmPolicy, ANoncePsaCannotDrawFailsTheSealAndIsReportedWithItsStatus)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetGenerateRandomResult(PSA_ERROR_GENERIC_ERROR);

    CHECK_FALSE(policy->SealRecord(policy, &record));

    CALLED_FAKE(ZephyrPsaFake_AeadEncrypt, NEVER);
    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_SEAL_FAILED,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_NONCE_FAILED,
        PSA_ERROR_GENERIC_ERROR
    );
}

TEST(SolidSyslogZephyrAesGcmPolicy, AnEncryptionPsaFailsFailsTheSealLeavesTheBodyAloneAndIsReported)
{
    const uint8_t untouched[] = {0x10, 0x20, 0x30, 0x40, 0x50, 0x60};
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadEncryptResult(PSA_ERROR_GENERIC_ERROR);

    CHECK_FALSE(policy->SealRecord(policy, &record));

    MEMCMP_EQUAL(untouched, content, sizeof untouched);
    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_SEAL_FAILED,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_ENCRYPT_FAILED,
        PSA_ERROR_GENERIC_ERROR
    );
}

TEST(SolidSyslogZephyrAesGcmPolicy, ASealUnderAKeyPsaDoesNotHoldReportsTheKeyUnavailable)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadEncryptResult(PSA_ERROR_INVALID_HANDLE);

    CHECK_FALSE(policy->SealRecord(policy, &record));

    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_KEY_UNAVAILABLE,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_KEY_UNAVAILABLE,
        PSA_ERROR_INVALID_HANDLE
    );
}

TEST(SolidSyslogZephyrAesGcmPolicy, OpenDecryptsTheBodyAndItsTagUnderTheKeyWithTheHeaderAsAssociatedData)
{
    uint8_t sealedTrailer[28];
    memset(sealedTrailer, 0x0B, 12);
    memset(&sealedTrailer[12], 0x7C, 16);
    memcpy(trailer, sealedTrailer, sizeof trailer);
    uint8_t bodyThenTag[4 + 16] = {0x30, 0x40, 0x50, 0x60};
    memset(&bodyThenTag[4], 0x7C, 16);

    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_OPENED, policy->OpenRecord(policy, &record));

    CALLED_FAKE(ZephyrPsaFake_AeadDecrypt, ONCE);
    const struct ZephyrPsaFakeAeadCall* call = ZephyrPsaFake_LastAeadDecrypt();
    LONGS_EQUAL(0x5678, call->Key);
    LONGS_EQUAL(PSA_ALG_GCM, call->Algorithm);
    LONGS_EQUAL(12, call->NonceLength);
    MEMCMP_EQUAL(sealedTrailer, call->Nonce, 12);
    POINTERS_EQUAL(content, call->AdditionalData);
    LONGS_EQUAL(2, call->AdditionalDataLength);
    LONGS_EQUAL(sizeof bodyThenTag, call->InputLength);
    MEMCMP_EQUAL(bodyThenTag, call->Input, sizeof bodyThenTag);
    CHECK_FALSE(call->InputAndOutputOverlap);
}

TEST(SolidSyslogZephyrAesGcmPolicy, OpenLeavesThePlaintextOverTheBody)
{
    const uint8_t opened[] = {0x10, 0x20, 0x30 ^ 0xFF, 0x40 ^ 0xFF, 0x50 ^ 0xFF, 0x60 ^ 0xFF};

    policy->OpenRecord(policy, &record);

    MEMCMP_EQUAL(opened, content, sizeof opened);
    LONGS_EQUAL(4, ZephyrPsaFake_LastAeadDecrypt()->OutputSize);
}

TEST(SolidSyslogZephyrAesGcmPolicy, ARecordPsaFindsAlteredIsRejectedAndNotReported)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_SIGNATURE);

    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_REJECTED, policy->OpenRecord(policy, &record));

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogZephyrAesGcmPolicy, ADecryptionPsaFailsCouldNotRunAndIsReportedWithItsStatus)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_GENERIC_ERROR);

    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_COULD_NOT_RUN, policy->OpenRecord(policy, &record));

    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_OPEN_FAILED,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_DECRYPT_FAILED,
        PSA_ERROR_GENERIC_ERROR
    );
}

TEST(SolidSyslogZephyrAesGcmPolicy, ARecordWithABodyLargerThanThePolicySealsIsRejected)
{
    static uint8_t tooLarge[2 + SOLIDSYSLOG_MAX_MESSAGE_SIZE + 1];
    record = {tooLarge, sizeof tooLarge, 2, trailer};

    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_REJECTED, policy->OpenRecord(policy, &record));

    CALLED_FAKE(ZephyrPsaFake_AeadDecrypt, NEVER);
}

TEST(SolidSyslogZephyrAesGcmPolicy, AnOpenUnderAKeyPsaDoesNotHoldReportsTheKeyUnavailable)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_HANDLE);

    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_COULD_NOT_RUN, policy->OpenRecord(policy, &record));

    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_KEY_UNAVAILABLE,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_KEY_UNAVAILABLE,
        PSA_ERROR_INVALID_HANDLE
    );
}

TEST(SolidSyslogZephyrAesGcmPolicy, AKeyThatStaysUnavailableIsReportedOnce)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_HANDLE);
    ZephyrPsaFake_SetAeadEncryptResult(PSA_ERROR_INVALID_HANDLE);

    policy->OpenRecord(policy, &record);
    policy->OpenRecord(policy, &record);
    policy->SealRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrAesGcmPolicy, AnOpenedRecordEndsTheRunSoTheNextFaultIsReportedAgain)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_HANDLE);
    policy->OpenRecord(policy, &record);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_SUCCESS);
    policy->OpenRecord(policy, &record);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_HANDLE);

    policy->OpenRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrAesGcmPolicy, ARejectedRecordEndsTheRunSoTheNextFaultIsReportedAgain)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_HANDLE);
    policy->OpenRecord(policy, &record);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_SIGNATURE);
    policy->OpenRecord(policy, &record);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_HANDLE);

    policy->OpenRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrAesGcmPolicy, ASealedRecordEndsTheRunSoTheNextFaultIsReportedAgain)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadEncryptResult(PSA_ERROR_INVALID_HANDLE);
    policy->SealRecord(policy, &record);
    ZephyrPsaFake_SetAeadEncryptResult(PSA_SUCCESS);
    policy->SealRecord(policy, &record);
    ZephyrPsaFake_SetAeadEncryptResult(PSA_ERROR_INVALID_HANDLE);

    policy->SealRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrAesGcmPolicy, ANewPolicyReportsItsFirstFaultEvenAfterAnEarlierOneInTheSameSlotWasLatched)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadEncryptResult(PSA_ERROR_INVALID_HANDLE);
    policy->SealRecord(policy, &record);
    SolidSyslogZephyrAesGcmPolicy_Destroy(policy);
    policy = SolidSyslogZephyrAesGcmPolicy_Create(&config);

    policy->SealRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrAesGcmPolicy, ASealOfABodyLargerThanThePolicySealsFailsAndIsReportedWithPsasStatus)
{
    static uint8_t tooLarge[2 + SOLIDSYSLOG_MAX_MESSAGE_SIZE + 1];
    record = {tooLarge, sizeof tooLarge, 2, trailer};
    ErrorHandlerFake_Install(nullptr);

    CHECK_FALSE(policy->SealRecord(policy, &record));

    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_SEAL_FAILED,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_ENCRYPT_FAILED,
        PSA_ERROR_BUFFER_TOO_SMALL
    );
}

TEST(SolidSyslogZephyrAesGcmPolicy, ARecordTooLargeToHaveBeenSealedEndsTheRunSoTheNextFaultIsReportedAgain)
{
    static uint8_t                          tooLarge[2 + SOLIDSYSLOG_MAX_MESSAGE_SIZE + 1];
    const struct SolidSyslogSecurityRecord  sealable = record;
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetAeadDecryptResult(PSA_ERROR_INVALID_HANDLE);
    policy->OpenRecord(policy, &record);
    record = {tooLarge, sizeof tooLarge, 2, trailer};
    policy->OpenRecord(policy, &record);
    record = sealable;

    policy->OpenRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}
