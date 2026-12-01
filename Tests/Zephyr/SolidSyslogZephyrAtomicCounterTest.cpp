#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include "SolidSyslogAtomicCounter.h"
#include "SolidSyslogAtomicCounterErrors.h"
#include "SolidSyslogAtomicCounterTestHelper.h"
#include "SolidSyslogError.h"
#include "SolidSyslogZephyrAtomicCounter.h"
#include "SolidSyslogZephyrAtomicCounterErrors.h"
#include "ZephyrAtomicFake.h"

static struct SolidSyslogAtomicCounter* hookedCounter = nullptr;

static void AnotherThreadSetsTheCounterTo41(void)
{
    TestAtomicCounter_Init(hookedCounter, 41U);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrAtomicCounter)
{
    struct SolidSyslogAtomicCounter* counter = nullptr;

    void setup() override
    {
        ZephyrAtomicFake_Reset();
        counter = SolidSyslogZephyrAtomicCounter_Create();
        hookedCounter = counter;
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

// The value moves between the adapter's read and its swap, as it does when
// another thread logs at the same moment. The swap is refused and the adapter
// reads again, so no two callers are handed the same number.
TEST(SolidSyslogZephyrAtomicCounter, IncrementStartsAgainWhenTheValueChangesUnderIt)
{
    ZephyrAtomicFake_SetCasHook(AnotherThreadSetsTheCounterTo41);

    LONGS_EQUAL(42, SolidSyslogAtomicCounter_Increment(counter));
}

TEST(SolidSyslogZephyrAtomicCounter, IncrementAtTheLargestSequenceIdReturnsToOne)
{
    TestAtomicCounter_Init(counter, SOLIDSYSLOG_SEQUENCE_ID_MAX);

    LONGS_EQUAL(1, SolidSyslogAtomicCounter_Increment(counter));
}

TEST(SolidSyslogZephyrAtomicCounter, TheErrorSourceNamesItsDetailsThroughAtomicCounterErrors)
{
    CHECK(SolidSyslogAtomicCounterErrors_Name == SolidSyslogZephyrAtomicCounterErrorSource.DetailName);
}

TEST(SolidSyslogZephyrAtomicCounter, ACounterInAReusedSlotStartsAgain)
{
    (void) SolidSyslogAtomicCounter_Increment(counter);
    SolidSyslogZephyrAtomicCounter_Destroy(counter);

    counter = SolidSyslogZephyrAtomicCounter_Create();

    LONGS_EQUAL(1, SolidSyslogAtomicCounter_Increment(counter));
}
