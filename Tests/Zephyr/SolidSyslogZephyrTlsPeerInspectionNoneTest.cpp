#include "CppUTest/TestHarness.h"

#include <cstdint>

#include "ZephyrSocketFake.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsPeerInspection.h"

static const int TEST_DESCRIPTOR = 7;

// clang-format off
TEST_GROUP(SolidSyslogZephyrTlsPeerInspectionNone)
{
    uint32_t verdict = 0U;

    void setup() override
    {
        ZephyrSocketFake_Reset();
    }
};

// clang-format on

TEST(SolidSyslogZephyrTlsPeerInspectionNone, EveryRefusalIsARejectedHandshake)
{
    LONGS_EQUAL(SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED, SolidSyslogZephyrTlsPeerInspection_Detail(0x8U));
}

TEST(SolidSyslogZephyrTlsPeerInspectionNone, WatchSucceedsAndAsksZephyrNothing)
{
    LONGS_EQUAL(0, SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &verdict));

    LONGS_EQUAL(0U, ZephyrSocketFake_SetSockOptCallCount());
}

TEST(SolidSyslogZephyrTlsPeerInspectionNone, WatchLeavesNothingFoundAgainstThePeer)
{
    verdict = 0x8U;

    SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &verdict);

    LONGS_EQUAL(0U, verdict);
}
