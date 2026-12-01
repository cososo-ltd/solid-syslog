#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/net_ip.h>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAddressErrors.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogAddressErrors.h"
#include "SolidSyslogError.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrAddress)
{
    struct SolidSyslogAddress* address = nullptr;

    void setup() override
    {
        address = SolidSyslogZephyrAddress_Create();
    }

    void teardown() override
    {
        SolidSyslogZephyrAddress_Destroy(address);
    }
};

// clang-format on


TEST(SolidSyslogZephyrAddress, AsSockaddrInRoundTripsBytes)
{
    struct net_sockaddr_in expected = {};
    expected.sin_family = NET_AF_INET;
    expected.sin_port = net_htons(514U);
    expected.sin_addr.s_addr = net_htonl(0x7F000001U);

    *SolidSyslogZephyrAddress_AsSockaddrIn(address) = expected;

    const struct net_sockaddr_in* actual = SolidSyslogZephyrAddress_AsConstSockaddrIn(address);
    MEMCMP_EQUAL(&expected, actual, sizeof(expected));
}
