#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>

#include <cstdint>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "ZephyrSocketFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrResolver.h"
#include "SolidSyslogZephyrResolverErrors.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolver.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogResolverErrors.h"
#include "SolidSyslogError.h"

// clang-format off
// 6514 rather than 514: 514 is 0x0202, so host and network order are the same
// bytes and an assertion on the port would hold whichever the adapter wrote.
static const char* const TEST_HOST            = "collector.example.test";
static const char* const TEST_ALTERNATE_HOST  = "elsewhere.example.test";
static const uint32_t    TEST_IPV4_HOST_ORDER = 0xC000020AU;
static const uint16_t    TEST_PORT            = 6514U;
static const uint16_t    TEST_ALTERNATE_PORT  = 9999U;
static const int         TEST_OTHER_FAMILY    = NET_AF_INET + 1;
// clang-format on

// clang-format off
TEST_GROUP(SolidSyslogZephyrResolver)
{
    struct SolidSyslogResolver* resolver = nullptr;
    struct SolidSyslogAddress*  result   = nullptr;

    void setup() override
    {
        ZephyrSocketFake_Reset();
        resolver = SolidSyslogZephyrResolver_Create();
        result   = SolidSyslogZephyrAddress_Create();
        // Installed after the pool draws above, so an event count starts clean.
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogZephyrAddress_Destroy(result);
        SolidSyslogZephyrResolver_Destroy(resolver);
    }

    bool Resolve(const char* host, uint16_t port, enum SolidSyslogTransport transport = SOLIDSYSLOG_TRANSPORT_UDP) const
    {
        return SolidSyslogResolver_Resolve(resolver, transport, host, port, result);
    }

    // NOLINTNEXTLINE(modernize-use-nodiscard) -- used through accessor syntax in tests
    const struct net_sockaddr_in* Result() const
    {
        return SolidSyslogZephyrAddress_AsConstSockaddrIn(result);
    }
};

// clang-format on

TEST(SolidSyslogZephyrResolver, ResolveWritesTheResolvedIpv4Endpoint)
{
    ZephyrSocketFake_SetLookupResult(TEST_IPV4_HOST_ORDER);

    CHECK_TRUE(Resolve(TEST_HOST, TEST_PORT));

    LONGS_EQUAL(NET_AF_INET, Result()->sin_family);
    LONGS_EQUAL(net_htons(TEST_PORT), Result()->sin_port);
    LONGS_EQUAL(net_htonl(TEST_IPV4_HOST_ORDER), Result()->sin_addr.s_addr);
}
