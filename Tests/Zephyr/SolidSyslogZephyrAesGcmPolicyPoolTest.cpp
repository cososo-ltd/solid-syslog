#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogAesGcmPolicyErrors.h"
#include "SolidSyslogNullSecurityPolicy.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAesGcmPolicy.h"
#include "SolidSyslogZephyrAesGcmPolicyErrors.h"
#include "ZephyrPsaFake.h"

#define CHECK_IS_NULL_FALLBACK(handle) POINTERS_EQUAL(SolidSyslogNullSecurityPolicy_Get(), (handle))

// clang-format off
TEST_GROUP(SolidSyslogZephyrAesGcmPolicyPool)
{
    struct SolidSyslogZephyrAesGcmPolicyConfig config = {1};
    struct SolidSyslogSecurityPolicy* pooled[SOLIDSYSLOG_AES_GCM_POLICY_POOL_SIZE] = {};
    struct SolidSyslogSecurityPolicy* overflow = nullptr;

    void setup() override
    {
        ZephyrPsaFake_Reset();
    }

    void teardown() override
    {
        for (auto* handle : pooled)
        {
            if (handle != nullptr)
            {
                SolidSyslogZephyrAesGcmPolicy_Destroy(handle);
            }
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogZephyrAesGcmPolicy_Create(&config);
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrAesGcmPolicyPool, CreateReturnsHandleDistinctFromFallback)
{
    pooled[0] = SolidSyslogZephyrAesGcmPolicy_Create(&config);

    CHECK_TRUE(pooled[0] != SolidSyslogNullSecurityPolicy_Get());
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, FillingPoolThenOverflowReturnsNullFallback)
{
    FillPool();

    overflow = SolidSyslogZephyrAesGcmPolicy_Create(&config);

    CHECK_IS_NULL_FALLBACK(overflow);
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrAesGcmPolicy_Create(&config);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrAesGcmPolicyErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, NullConfigReturnsNullFallback)
{
    CHECK_IS_NULL_FALLBACK(SolidSyslogZephyrAesGcmPolicy_Create(nullptr));
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, BadConfigReportsError)
{
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrAesGcmPolicy_Create(nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrAesGcmPolicyErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_BAD_CONFIG
    );
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrAesGcmPolicy_Create(&config);

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, DestroyOfUnknownHandleReportsWarning)
{
    struct SolidSyslogSecurityPolicy stranger = {};
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrAesGcmPolicy_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
        &SolidSyslogZephyrAesGcmPolicyErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogZephyrAesGcmPolicy_Create(&config);
    SolidSyslogZephyrAesGcmPolicy_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrAesGcmPolicy_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
        &SolidSyslogZephyrAesGcmPolicyErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_AES_GCM_POLICY_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, TheErrorSourceNamesItsDetailsThroughAesGcmPolicyErrors)
{
    FUNCTIONPOINTERS_EQUAL(SolidSyslogAesGcmPolicyErrors_Name, SolidSyslogZephyrAesGcmPolicyErrorSource.DetailName);
}

TEST(SolidSyslogZephyrAesGcmPolicyPool, ANullKeyIdReturnsNullFallback)
{
    config.Key = PSA_KEY_ID_NULL;

    CHECK_IS_NULL_FALLBACK(SolidSyslogZephyrAesGcmPolicy_Create(&config));
}
