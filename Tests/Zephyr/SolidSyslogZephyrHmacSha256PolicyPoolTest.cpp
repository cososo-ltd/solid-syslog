#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogHmacSha256PolicyErrors.h"
#include "SolidSyslogNullSecurityPolicy.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrHmacSha256Policy.h"
#include "SolidSyslogZephyrHmacSha256PolicyErrors.h"
#include "ZephyrPsaFake.h"

#define CHECK_IS_NULL_FALLBACK(handle) POINTERS_EQUAL(SolidSyslogNullSecurityPolicy_Get(), (handle))

// clang-format off
TEST_GROUP(SolidSyslogZephyrHmacSha256PolicyPool)
{
    struct SolidSyslogZephyrHmacSha256PolicyConfig config = {1};
    struct SolidSyslogSecurityPolicy* pooled[SOLIDSYSLOG_HMAC_SHA256_POLICY_POOL_SIZE] = {};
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
                SolidSyslogZephyrHmacSha256Policy_Destroy(handle);
            }
        }
        ConfigLockFake_Uninstall();
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = SolidSyslogZephyrHmacSha256Policy_Create(&config);
        }
    }
};

// clang-format on

TEST(SolidSyslogZephyrHmacSha256PolicyPool, CreateReturnsHandleDistinctFromFallback)
{
    pooled[0] = SolidSyslogZephyrHmacSha256Policy_Create(&config);

    CHECK_TRUE(pooled[0] != SolidSyslogNullSecurityPolicy_Get());
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, FillingPoolThenOverflowReturnsNullFallback)
{
    FillPool();

    overflow = SolidSyslogZephyrHmacSha256Policy_Create(&config);

    CHECK_IS_NULL_FALLBACK(overflow);
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, ExhaustedCreateReportsError)
{
    ErrorHandlerFake_Install(nullptr);
    FillPool();

    overflow = SolidSyslogZephyrHmacSha256Policy_Create(&config);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrHmacSha256PolicyErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, NullConfigReturnsNullFallback)
{
    CHECK_IS_NULL_FALLBACK(SolidSyslogZephyrHmacSha256Policy_Create(nullptr));
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, BadConfigReportsError)
{
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrHmacSha256Policy_Create(nullptr);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogZephyrHmacSha256PolicyErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_BAD_CONFIG
    );
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, CreateAcquiresAndReleasesConfigLockOnFirstFreeSlot)
{
    ConfigLockFake_Install();

    pooled[0] = SolidSyslogZephyrHmacSha256Policy_Create(&config);

    CALLED_FAKE(ConfigLockFake_Lock, ONCE);
    CALLED_FAKE(ConfigLockFake_Unlock, ONCE);
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, DestroyOfUnknownHandleReportsWarning)
{
    struct SolidSyslogSecurityPolicy stranger = {};
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrHmacSha256Policy_Destroy(&stranger);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
        &SolidSyslogZephyrHmacSha256PolicyErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, DestroyOfStaleHandleReportsWarning)
{
    pooled[0] = SolidSyslogZephyrHmacSha256Policy_Create(&config);
    SolidSyslogZephyrHmacSha256Policy_Destroy(pooled[0]);
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogZephyrHmacSha256Policy_Destroy(pooled[0]);
    pooled[0] = nullptr;

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
        &SolidSyslogZephyrHmacSha256PolicyErrorSource,
        SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
        SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_UNKNOWN_DESTROY
    );
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, TheErrorSourceNamesItsDetailsThroughHmacSha256PolicyErrors)
{
    FUNCTIONPOINTERS_EQUAL(
        SolidSyslogHmacSha256PolicyErrors_Name,
        SolidSyslogZephyrHmacSha256PolicyErrorSource.DetailName
    );
}

TEST(SolidSyslogZephyrHmacSha256PolicyPool, ANullKeyIdReturnsNullFallback)
{
    config.Key = PSA_KEY_ID_NULL;

    CHECK_IS_NULL_FALLBACK(SolidSyslogZephyrHmacSha256Policy_Create(&config));
}
