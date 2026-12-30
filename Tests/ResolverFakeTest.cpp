#include "AddressFake.h"
#include "ResolverFake.h"
#include "SolidSyslogResolver.h"
#include "SolidSyslogTransport.h"
#include "CppUTest/TestHarness.h"

// clang-format off
TEST_GROUP(ResolverFake)
{
    void setup() override
    {
        ResolverFake_Reset();
    }
};

// clang-format on

TEST(ResolverFake, ResolvesWhateverItIsAsked)
{
    CHECK_TRUE(
        SolidSyslogResolver_Resolve(ResolverFake_Get(), SOLIDSYSLOG_TRANSPORT_TCP, "any", 514, 0U, AddressFake_Get())
    );
}

TEST(ResolverFake, CountsResolves)
{
    SolidSyslogResolver_Resolve(ResolverFake_Get(), SOLIDSYSLOG_TRANSPORT_TCP, "any", 514, 0U, AddressFake_Get());
    LONGS_EQUAL(1, ResolverFake_ResolveCallCount());
}

TEST(ResolverFake, RemembersThePositionItWasLastAskedFor)
{
    SolidSyslogResolver_Resolve(ResolverFake_Get(), SOLIDSYSLOG_TRANSPORT_TCP, "any", 514, 3U, AddressFake_Get());
    LONGS_EQUAL(3, ResolverFake_LastPosition());
}

TEST(ResolverFake, ResolvesNothingWhileToldToFail)
{
    ResolverFake_SetFails(true);
    CHECK_FALSE(
        SolidSyslogResolver_Resolve(ResolverFake_Get(), SOLIDSYSLOG_TRANSPORT_TCP, "any", 514, 0U, AddressFake_Get())
    );
}

TEST(ResolverFake, ResetStopsItFailing)
{
    ResolverFake_SetFails(true);
    ResolverFake_Reset();
    CHECK_TRUE(
        SolidSyslogResolver_Resolve(ResolverFake_Get(), SOLIDSYSLOG_TRANSPORT_TCP, "any", 514, 0U, AddressFake_Get())
    );
}
