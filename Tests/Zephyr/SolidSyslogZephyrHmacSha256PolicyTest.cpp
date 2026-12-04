#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogHmacSha256PolicyErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSecurityPolicyCategories.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogZephyrHmacSha256Policy.h"
#include "SolidSyslogZephyrHmacSha256PolicyErrors.h"
#include "ZephyrPsaFake.h"

#include <psa/crypto.h>

// clang-format off
TEST_GROUP(SolidSyslogZephyrHmacSha256Policy)
{
    struct SolidSyslogZephyrHmacSha256PolicyConfig config = {0x1234};
    struct SolidSyslogSecurityPolicy* policy = nullptr;
    uint8_t content[4] = {0x10, 0x20, 0x30, 0x40};
    uint8_t trailer[32] = {};
    struct SolidSyslogSecurityRecord record = {content, sizeof content, 2, trailer};

    void setup() override
    {
        ZephyrPsaFake_Reset();
        policy = SolidSyslogZephyrHmacSha256Policy_Create(&config);
    }

    void teardown() override
    {
        SolidSyslogZephyrHmacSha256Policy_Destroy(policy);
    }
};

// clang-format on

TEST(SolidSyslogZephyrHmacSha256Policy, TrailerSizeIsThirtyTwo)
{
    LONGS_EQUAL(32, policy->TrailerSize);
}

TEST(SolidSyslogZephyrHmacSha256Policy, SealAsksPsaForAnHmacSha256OfTheContentIntoTheTrailer)
{
    CHECK_TRUE(policy->SealRecord(policy, &record));

    CALLED_FAKE(ZephyrPsaFake_MacCompute, ONCE);
    LONGS_EQUAL(0x1234, ZephyrPsaFake_LastMacComputeKey());
    LONGS_EQUAL(PSA_ALG_HMAC(PSA_ALG_SHA_256), ZephyrPsaFake_LastMacComputeAlgorithm());
    POINTERS_EQUAL(content, ZephyrPsaFake_LastMacComputeInput());
    LONGS_EQUAL(sizeof content, ZephyrPsaFake_LastMacComputeInputLength());
    POINTERS_EQUAL(trailer, ZephyrPsaFake_LastMacComputeMac());
    LONGS_EQUAL(32, ZephyrPsaFake_LastMacComputeMacSize());
}

// Asserts the policy raised exactly this fault, with PSA's status behind it.
#define CHECK_FAULT_REPORTED(category, code, status)   \
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(        \
        SOLIDSYSLOG_SEVERITY_ERROR,                    \
        &SolidSyslogZephyrHmacSha256PolicyErrorSource, \
        category,                                      \
        code,                                          \
        status                                         \
    )

TEST(SolidSyslogZephyrHmacSha256Policy, ASealPsaFailsIsReportedWithItsStatus)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacComputeResult(PSA_ERROR_GENERIC_ERROR);

    CHECK_FALSE(policy->SealRecord(policy, &record));

    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_SEAL_FAILED,
        SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_HMAC_FAILED,
        PSA_ERROR_GENERIC_ERROR
    );
}

TEST(SolidSyslogZephyrHmacSha256Policy, ASealUnderAKeyPsaDoesNotHoldReportsTheKeyUnavailable)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacComputeResult(PSA_ERROR_INVALID_HANDLE);

    CHECK_FALSE(policy->SealRecord(policy, &record));

    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_KEY_UNAVAILABLE,
        SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_KEY_UNAVAILABLE,
        PSA_ERROR_INVALID_HANDLE
    );
}

TEST(SolidSyslogZephyrHmacSha256Policy, OpenAsksPsaToVerifyTheTrailerAgainstTheContent)
{
    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_OPENED, policy->OpenRecord(policy, &record));

    CALLED_FAKE(ZephyrPsaFake_MacVerify, ONCE);
    LONGS_EQUAL(0x1234, ZephyrPsaFake_LastMacVerifyKey());
    LONGS_EQUAL(PSA_ALG_HMAC(PSA_ALG_SHA_256), ZephyrPsaFake_LastMacVerifyAlgorithm());
    POINTERS_EQUAL(content, ZephyrPsaFake_LastMacVerifyInput());
    LONGS_EQUAL(sizeof content, ZephyrPsaFake_LastMacVerifyInputLength());
    POINTERS_EQUAL(trailer, ZephyrPsaFake_LastMacVerifyMac());
    LONGS_EQUAL(32, ZephyrPsaFake_LastMacVerifyMacLength());
}

TEST(SolidSyslogZephyrHmacSha256Policy, ATagPsaFindsWrongIsRejectedAndNotReported)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_INVALID_SIGNATURE);

    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_REJECTED, policy->OpenRecord(policy, &record));

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogZephyrHmacSha256Policy, AnOpenPsaFailsCouldNotRunAndIsReportedWithItsStatus)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_GENERIC_ERROR);

    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_COULD_NOT_RUN, policy->OpenRecord(policy, &record));

    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_OPEN_FAILED,
        SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_HMAC_FAILED,
        PSA_ERROR_GENERIC_ERROR
    );
}

TEST(SolidSyslogZephyrHmacSha256Policy, AnOpenUnderAKeyPsaDoesNotHoldReportsTheKeyUnavailable)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_INVALID_HANDLE);

    LONGS_EQUAL(SOLIDSYSLOG_SECURITY_POLICY_OPEN_COULD_NOT_RUN, policy->OpenRecord(policy, &record));

    CHECK_FAULT_REPORTED(
        SOLIDSYSLOG_CAT_SECURITY_POLICY_KEY_UNAVAILABLE,
        SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_KEY_UNAVAILABLE,
        PSA_ERROR_INVALID_HANDLE
    );
}

TEST(SolidSyslogZephyrHmacSha256Policy, AKeyThatStaysUnavailableIsReportedOnce)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_INVALID_HANDLE);
    ZephyrPsaFake_SetMacComputeResult(PSA_ERROR_INVALID_HANDLE);

    policy->OpenRecord(policy, &record);
    policy->OpenRecord(policy, &record);
    policy->SealRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrHmacSha256Policy, AnOpenedRecordEndsTheRunSoTheNextFaultIsReportedAgain)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_INVALID_HANDLE);
    policy->OpenRecord(policy, &record);
    ZephyrPsaFake_SetMacVerifyResult(PSA_SUCCESS);
    policy->OpenRecord(policy, &record);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_INVALID_HANDLE);

    policy->OpenRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrHmacSha256Policy, ARejectedRecordEndsTheRunSoTheNextFaultIsReportedAgain)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_INVALID_HANDLE);
    policy->OpenRecord(policy, &record);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_INVALID_SIGNATURE);
    policy->OpenRecord(policy, &record);
    ZephyrPsaFake_SetMacVerifyResult(PSA_ERROR_INVALID_HANDLE);

    policy->OpenRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrHmacSha256Policy, ASealedRecordEndsTheRunSoTheNextFaultIsReportedAgain)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacComputeResult(PSA_ERROR_INVALID_HANDLE);
    policy->SealRecord(policy, &record);
    ZephyrPsaFake_SetMacComputeResult(PSA_SUCCESS);
    policy->SealRecord(policy, &record);
    ZephyrPsaFake_SetMacComputeResult(PSA_ERROR_INVALID_HANDLE);

    policy->SealRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrHmacSha256Policy, ANewPolicyReportsItsFirstFaultEvenAfterAnEarlierOneInTheSameSlotWasLatched)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrPsaFake_SetMacComputeResult(PSA_ERROR_INVALID_HANDLE);
    policy->SealRecord(policy, &record);
    SolidSyslogZephyrHmacSha256Policy_Destroy(policy);
    policy = SolidSyslogZephyrHmacSha256Policy_Create(&config);

    policy->SealRecord(policy, &record);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}
