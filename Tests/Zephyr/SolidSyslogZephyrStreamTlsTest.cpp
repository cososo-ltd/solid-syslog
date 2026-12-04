#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "ZephyrSocketFake.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrStream.h"

// clang-format off
TEST_GROUP(SolidSyslogZephyrStreamTls)
{
    sec_tag_t                                tags[2] = {11, 12};
    struct SolidSyslogZephyrStreamTls        tls     = {};
    struct SolidSyslogZephyrStreamConfig     config  = {};
    struct SolidSyslogStream*                stream  = nullptr;
    struct SolidSyslogAddress*               address = nullptr;

    void setup() override
    {
        ZephyrSocketFake_Reset();
        tls.SecurityTags     = tags;
        tls.SecurityTagCount = 2U;
        config.Tls           = &tls;
        address              = SolidSyslogZephyrAddress_Create();
        ErrorHandlerFake_Install(nullptr);
    }

    void teardown() override
    {
        SolidSyslogZephyrStream_Destroy(stream);
        SolidSyslogZephyrAddress_Destroy(address);
    }

    void Create()
    {
        stream = SolidSyslogZephyrStream_Create(&config);
    }

    [[nodiscard]] bool CreateAndOpen()
    {
        Create();
        return SolidSyslogStream_Open(stream, address);
    }
};

// clang-format on

TEST(SolidSyslogZephyrStreamTls, OpenTakesATlsSocketWhoseMinimumVersionIsTls12)
{
    CHECK_TRUE(CreateAndOpen());

    LONGS_EQUAL(NET_IPPROTO_TLS_1_2, ZephyrSocketFake_LastSocketProtocol());
}
