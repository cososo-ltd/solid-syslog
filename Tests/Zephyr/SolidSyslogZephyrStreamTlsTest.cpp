#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "ZephyrSocketFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrStream.h"
#include "SolidSyslogZephyrStreamErrors.h"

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

TEST(SolidSyslogZephyrStreamTls, OpenHandsTheSocketTheSecurityTagsBeforeItConnects)
{
    CHECK_TRUE(CreateAndOpen());

    LONGS_EQUAL(sizeof(tags), ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST));
    MEMCMP_EQUAL(tags, ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST), sizeof(tags));
    LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallsBeforeSetSockOpt(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST));
}

TEST(SolidSyslogZephyrStreamTls, OpenRequiresThePeerToBeVerified)
{
    CHECK_TRUE(CreateAndOpen());

    LONGS_EQUAL(ZSOCK_TLS_PEER_VERIFY_REQUIRED, ZephyrSocketFake_SetSockOptValue(ZSOCK_SOL_TLS, ZSOCK_TLS_PEER_VERIFY));
    LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallsBeforeSetSockOpt(ZSOCK_SOL_TLS, ZSOCK_TLS_PEER_VERIFY));
}

TEST(SolidSyslogZephyrStreamTls, OpenNamesThePeerTheCertificateMustBeFor)
{
    tls.PeerHostname   = "collector.test";
    tls.VerifyPeerName = true;

    CHECK_TRUE(CreateAndOpen());

    STRCMP_EQUAL(
        "collector.test",
        static_cast<const char*>(ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME))
    );
    LONGS_EQUAL(14U, ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
    LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallsBeforeSetSockOpt(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
}

TEST(SolidSyslogZephyrStreamTls, AStreamThatOptsOutOfTheNameCheckTellsZephyrToCheckNoName)
{
    tls.PeerHostname   = "collector.test";
    tls.VerifyPeerName = false;

    CHECK_TRUE(CreateAndOpen());

    CHECK_TRUE(ZephyrSocketFake_SetSockOptWasCalled(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
    POINTERS_EQUAL(nullptr, ZephyrSocketFake_SetSockOptPointer(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
    LONGS_EQUAL(0U, ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
    LONGS_EQUAL(0, ErrorHandlerFake_HandleCallCount());
}

TEST(SolidSyslogZephyrStreamTls, AStreamThatDeclaresNoPeerNameSaysThePeerIsUnnamedAndStillOpens)
{
    tls.PeerHostname   = nullptr;
    tls.VerifyPeerName = true;

    CHECK_TRUE(CreateAndOpen());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_SERVER_NAME_NOT_SET
    );
}

TEST(SolidSyslogZephyrStreamTls, AStreamGivenNoSecurityTagsIsNotCreatedBecauseNothingCouldAuthoriseThePeer)
{
    tls.SecurityTagCount = 0U;

    Create();

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), stream);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_NO_PEER_AUTHORISATION
    );
}

TEST(SolidSyslogZephyrStreamTls, AStreamGivenACountAndNoTagsIsNotCreated)
{
    tls.SecurityTags = nullptr;

    Create();

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), stream);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_NULL_CREDENTIALS
    );
}

TEST(SolidSyslogZephyrStreamTls, AStreamGivenATagThatNamesNothingIsNotCreated)
{
    tags[1] = SEC_TAG_TLS_INVALID;

    Create();

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), stream);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_NULL_CREDENTIALS
    );
}
