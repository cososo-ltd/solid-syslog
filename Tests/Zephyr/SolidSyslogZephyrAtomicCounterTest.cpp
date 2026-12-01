#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "SolidSyslogAtomicCounter.h"
#include "SolidSyslogAtomicCounterErrors.h"
#include "SolidSyslogError.h"
#include "SolidSyslogZephyrAtomicCounter.h"
#include "SolidSyslogZephyrAtomicCounterErrors.h"
#include "ZephyrAtomicFake.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrAtomicCounter)
{
    struct SolidSyslogAtomicCounter* counter = nullptr;

    void setup() override
    {
        ZephyrAtomicFake_Reset();
        counter = SolidSyslogZephyrAtomicCounter_Create();
    }

    void teardown() override
    {
        SolidSyslogZephyrAtomicCounter_Destroy(counter);
    }
};

// clang-format on

TEST(SolidSyslogZephyrAtomicCounter, FirstIncrementReturnsOne)
{
    LONGS_EQUAL(1, SolidSyslogAtomicCounter_Increment(counter));
}

TEST(SolidSyslogZephyrAtomicCounter, SecondIncrementReturnsTwo)
{
    (void) SolidSyslogAtomicCounter_Increment(counter);

    LONGS_EQUAL(2, SolidSyslogAtomicCounter_Increment(counter));
}
