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
