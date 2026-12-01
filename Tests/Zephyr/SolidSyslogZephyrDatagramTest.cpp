#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>

#include <cerrno>
#include <cstdint>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "ZephyrSocketFake.h"
#include "SolidSyslogDatagram.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogZephyrDatagram.h"
#include "SolidSyslogZephyrDatagramErrors.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogDatagramErrors.h"
#include "SolidSyslogError.h"

// clang-format off
// 6514 rather than 514: 514 is 0x0202, so host and network order are the same
// bytes and an assertion on the port would hold whichever the adapter wrote.
static const char     TEST_PAYLOAD[]    = "<14>1 message";
static const size_t   TEST_PAYLOAD_SIZE = sizeof(TEST_PAYLOAD) - 1U;
static const uint16_t TEST_PORT         = 6514U;
static const uint32_t TEST_IPV4         = 0xC000020AU;
static const int      TEST_DESCRIPTOR   = 7;
// clang-format on

// clang-format off
#define CHECK_SOCKET_CLOSED_ONCE(descriptor)                           \
    {                                                                  \
        LONGS_EQUAL(1U, ZephyrSocketFake_CloseCallCount());             \
        LONGS_EQUAL((descriptor), ZephyrSocketFake_LastClosedSocket()); \
    }
// clang-format on

static size_t FakeGetPayloadLimit_ReturnValue;
static void* FakeGetPayloadLimit_LastContext;

static void FakeGetPayloadLimit_Reset()
{
    FakeGetPayloadLimit_ReturnValue = 0U;
    FakeGetPayloadLimit_LastContext = nullptr;
}

static size_t FakeGetPayloadLimit(void* context)
{
    FakeGetPayloadLimit_LastContext = context;
    return FakeGetPayloadLimit_ReturnValue;
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrDatagram)
{
    struct SolidSyslogDatagram* datagram = nullptr;
    struct SolidSyslogAddress*  address  = nullptr;

    void setup() override
    {
        ZephyrSocketFake_Reset();
        datagram = SolidSyslogZephyrDatagram_Create(nullptr);
        address  = SolidSyslogZephyrAddress_Create();
        struct net_sockaddr_in* sin = SolidSyslogZephyrAddress_AsSockaddrIn(address);
        sin->sin_family         = NET_AF_INET;
        sin->sin_port           = net_htons(TEST_PORT);
        sin->sin_addr.s_addr    = net_htonl(TEST_IPV4);
        // Installed after the pool draws above, so an event count starts clean.
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogZephyrAddress_Destroy(address);
        SolidSyslogZephyrDatagram_Destroy(datagram);
    }

    /* Replace the fixture's datagram with one configured to ask the fake
       getter, with the fake's state cleared. */
    void recreateWithGetter(void* context)
    {
        FakeGetPayloadLimit_Reset();
        const struct SolidSyslogZephyrDatagramConfig tuned = {FakeGetPayloadLimit, context};
        SolidSyslogZephyrDatagram_Destroy(datagram);
        datagram = SolidSyslogZephyrDatagram_Create(&tuned);
    }

    [[nodiscard]] enum SolidSyslogDatagramSendResult SendTo() const
    {
        return SolidSyslogDatagram_SendTo(datagram, TEST_PAYLOAD, TEST_PAYLOAD_SIZE, address);
    }
};

// clang-format on

TEST(SolidSyslogZephyrDatagram, OpenCreatesAnIpv4UdpSocket)
{
    CHECK_TRUE(SolidSyslogDatagram_Open(datagram));

    LONGS_EQUAL(1U, ZephyrSocketFake_SocketCallCount());
    LONGS_EQUAL(NET_AF_INET, ZephyrSocketFake_LastSocketFamily());
    LONGS_EQUAL(NET_SOCK_DGRAM, ZephyrSocketFake_LastSocketType());
    LONGS_EQUAL(NET_IPPROTO_UDP, ZephyrSocketFake_LastSocketProtocol());
}
