#include "BddTargetStoreReady.h"
#include "CppUTest/TestHarness.h"

// clang-format off
TEST_GROUP(BddTargetStoreReady)
{
    void setup() override
    {
        BddTargetStoreReady_Reset();
    }
};

// clang-format on

TEST(BddTargetStoreReady, TheStoreStartsReady)
{
    CHECK_TRUE(BddTargetStoreReady_Is(nullptr));
}

TEST(BddTargetStoreReady, AStoreSetNotReadyIsNotReady)
{
    CHECK_TRUE(BddTargetStoreReady_SetByName("store-ready", "no"));

    CHECK_FALSE(BddTargetStoreReady_Is(nullptr));
}

TEST(BddTargetStoreReady, AStoreSetReadyAgainIsReady)
{
    BddTargetStoreReady_SetByName("store-ready", "no");

    CHECK_TRUE(BddTargetStoreReady_SetByName("store-ready", "yes"));

    CHECK_TRUE(BddTargetStoreReady_Is(nullptr));
}

TEST(BddTargetStoreReady, AValueItDoesNotKnowIsRefused)
{
    CHECK_FALSE(BddTargetStoreReady_SetByName("store-ready", "maybe"));

    CHECK_TRUE(BddTargetStoreReady_Is(nullptr));
}

TEST(BddTargetStoreReady, AnotherNameIsNotItsToApply)
{
    CHECK_FALSE(BddTargetStoreReady_SetByName("key", "no"));
}

TEST(BddTargetStoreReady, ResetMakesTheStoreReady)
{
    BddTargetStoreReady_SetByName("store-ready", "no");

    BddTargetStoreReady_Reset();

    CHECK_TRUE(BddTargetStoreReady_Is(nullptr));
}
