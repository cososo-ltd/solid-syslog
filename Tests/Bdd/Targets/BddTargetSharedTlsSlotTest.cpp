#include "BddTargetSharedTlsSlot.h"
#include "BddTargetSwitchConfig.h"
#include "BddTargetTlsConfig.h"
#include "CppUTest/TestHarness.h"

// clang-format off
TEST_GROUP(BddTargetSharedTlsSlot)
{
    void setup() override
    {
        BddTargetTlsConfig_Reset();
        BddTargetSwitchConfig_SetByName("tls");
    }

    void teardown() override
    {
        BddTargetTlsConfig_Reset();
        BddTargetSwitchConfig_SetByName("udp");
    }
};

// clang-format on

TEST(BddTargetSharedTlsSlot, TheStreamVersionHoldsWhileNothingChanges)
{
    uint32_t before = BddTargetSharedTlsSlot_GetStreamVersion(nullptr);
    UNSIGNED_LONGS_EQUAL(before, BddTargetSharedTlsSlot_GetStreamVersion(nullptr));
}

TEST(BddTargetSharedTlsSlot, TheStreamVersionMovesWhenATlsSettingChanges)
{
    uint32_t before = BddTargetSharedTlsSlot_GetStreamVersion(nullptr);
    CHECK_TRUE(BddTargetTlsConfig_SetByName("tls-ca", "ca-b"));
    CHECK(BddTargetSharedTlsSlot_GetStreamVersion(nullptr) != before);
}

TEST(BddTargetSharedTlsSlot, TheStreamVersionMovesOnASwitchFromTlsToMutualTls)
{
    uint32_t before = BddTargetSharedTlsSlot_GetStreamVersion(nullptr);
    BddTargetSwitchConfig_SetByName("mtls");
    CHECK(BddTargetSharedTlsSlot_GetStreamVersion(nullptr) != before);
}

TEST(BddTargetSharedTlsSlot, TheStreamVersionMovesOnASwitchFromMutualTlsToTls)
{
    BddTargetSwitchConfig_SetByName("mtls");
    uint32_t before = BddTargetSharedTlsSlot_GetStreamVersion(nullptr);
    BddTargetSwitchConfig_SetByName("tls");
    CHECK(BddTargetSharedTlsSlot_GetStreamVersion(nullptr) != before);
}

TEST(BddTargetSharedTlsSlot, TheStreamVersionMovesWhenATlsSettingChangesInMutualTlsMode)
{
    BddTargetSwitchConfig_SetByName("mtls");
    uint32_t before = BddTargetSharedTlsSlot_GetStreamVersion(nullptr);
    CHECK_TRUE(BddTargetTlsConfig_SetByName("tls-ca", "ca-b"));
    CHECK(BddTargetSharedTlsSlot_GetStreamVersion(nullptr) != before);
}
