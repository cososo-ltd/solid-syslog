#include "CppUTest/TestHarness.h"

#include <cstdint>

#include "ZephyrSocketFake.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsRefusal.h"

static const int TEST_DESCRIPTOR = 7;

// clang-format off
TEST_GROUP(SolidSyslogZephyrTlsRefusalNone)
{
    uint32_t verdict = 0U;

    void setup() override
    {
        ZephyrSocketFake_Reset();
    }
};

// clang-format on

TEST(SolidSyslogZephyrTlsRefusalNone, EveryRefusalIsARejectedHandshake)
{
    LONGS_EQUAL(SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED, SolidSyslogZephyrTlsRefusal_Detail(0x8U));
}

TEST(SolidSyslogZephyrTlsRefusalNone, WatchSucceedsAndAsksZephyrNothing)
{
    LONGS_EQUAL(0, SolidSyslogZephyrTlsRefusal_Watch(TEST_DESCRIPTOR, &verdict));

    LONGS_EQUAL(0U, ZephyrSocketFake_SetSockOptCallCount());
}

TEST(SolidSyslogZephyrTlsRefusalNone, WatchLeavesNothingFoundAgainstThePeer)
{
    verdict = 0x8U;

    SolidSyslogZephyrTlsRefusal_Watch(TEST_DESCRIPTOR, &verdict);

    LONGS_EQUAL(0U, verdict);
}
