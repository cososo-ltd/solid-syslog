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
