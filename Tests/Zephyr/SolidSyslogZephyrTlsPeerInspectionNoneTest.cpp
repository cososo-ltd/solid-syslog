#include "CppUTest/TestHarness.h"

#include <cstdint>

#include "ZephyrSocketFake.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsPeerInspection.h"

static const int TEST_DESCRIPTOR = 7;

// clang-format off
TEST_GROUP(SolidSyslogZephyrTlsPeerInspectionNone)
{
    struct SolidSyslogZephyrTlsPeerInspection inspection = {};

    void setup() override
    {
        ZephyrSocketFake_Reset();
    }
};

// clang-format on

TEST(SolidSyslogZephyrTlsPeerInspectionNone, EveryRefusalIsARejectedHandshake)
{
    inspection.Found = 0x8U;

    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED,
        SolidSyslogZephyrTlsPeerInspection_Detail(&inspection)
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionNone, WatchSucceedsAndAsksZephyrNothing)
{
    LONGS_EQUAL(0, SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &inspection));

    LONGS_EQUAL(0U, ZephyrSocketFake_SetSockOptCallCount());
}

TEST(SolidSyslogZephyrTlsPeerInspectionNone, WatchLeavesNothingFoundAgainstThePeer)
{
    inspection.Found = 0x8U;

    SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &inspection);

    LONGS_EQUAL(0U, inspection.Found);
}

TEST(SolidSyslogZephyrTlsPeerInspectionNone, ABuildWithoutTheCallbackCannotInspectAPeer)
{
    CHECK_FALSE(SolidSyslogZephyrTlsPeerInspection_IsAvailable());
}

TEST(SolidSyslogZephyrTlsPeerInspectionNone, ATrustAnchorIsTakenAsRegisteredSoZephyrAlwaysVerifies)
{
    CHECK_TRUE(SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(nullptr, 0U));
}
