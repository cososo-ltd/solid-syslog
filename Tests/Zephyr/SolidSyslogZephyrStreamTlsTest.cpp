#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

#include <cerrno>
#include <cstdint>

#include "ConfigLockFake.h"
#include "ErrorHandlerFake.h"
#include "ZephyrSocketFake.h"
#include "ZephyrTlsPeerInspectionFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogStreamCategories.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogTlsStreamCategories.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrStream.h"
#include "SolidSyslogZephyrStreamErrors.h"

// clang-format off
static const int TEST_DESCRIPTOR = 7;
static const char* const TEST_SHA256_FINGERPRINT =
    "sha-256:00:01:02:03:04:05:06:07:08:09:0A:0B:0C:0D:0E:0F:10:11:12:13:14:15:16:17:18:19:1A:1B:1C:1D:1E:1F";
static const char* const TEST_OTHER_SHA256_FINGERPRINT =
    "sha-256:FF:01:02:03:04:05:06:07:08:09:0A:0B:0C:0D:0E:0F:10:11:12:13:14:15:16:17:18:19:1A:1B:1C:1D:1E:1F";

#define CHECK_SOCKET_CLOSED_ONCE(descriptor)                            \
    {                                                                   \
        LONGS_EQUAL(1U, ZephyrSocketFake_CloseCallCount());             \
        LONGS_EQUAL((descriptor), ZephyrSocketFake_LastClosedSocket()); \
    }

// The Open that fails because Zephyr would not take a setting of the session:
// nothing was connected, the socket went back, and the one event says which errno.
#define CHECK_SESSION_REFUSED_BEFORE_THE_CONNECT(nativeCode)          \
    {                                                                 \
        LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallCount());         \
        CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);                    \
        CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(                   \
            SOLIDSYSLOG_SEVERITY_ERROR,                               \
            &SolidSyslogZephyrStreamTlsErrorSource,                   \
            SOLIDSYSLOG_CAT_TLS_STREAM_INIT_FAILED,                   \
            SOLIDSYSLOG_TLS_STREAM_ERROR_SESSION_INIT_FAILED,         \
            (nativeCode)                                              \
        );                                                            \
    }

// clang-format on

namespace
{
void* const TEST_VERSION_CONTEXT = reinterpret_cast<void*>(0x5EEDU);
uint32_t FakeVersion_ReturnValue = 0U;
void* FakeVersion_LastContext = nullptr;

extern "C" uint32_t FakeVersion(void* context)
{
    FakeVersion_LastContext = context;
    return FakeVersion_ReturnValue;
}
} // namespace

// clang-format off
TEST_GROUP(SolidSyslogZephyrStreamTls)
{
    sec_tag_t                                tags[2] = {11, 12};
    const char*                              fingerprints[2] = {TEST_SHA256_FINGERPRINT, TEST_OTHER_SHA256_FINGERPRINT};
    const char* const*                       pins     = nullptr;
    size_t                                   pinCount = 0U;
    struct SolidSyslogZephyrStreamTls        tls     = {};
    struct SolidSyslogZephyrStreamConfig     config  = {};
    struct SolidSyslogStream*                stream  = nullptr;
    struct SolidSyslogAddress*               address = nullptr;

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrSocketFake_SetSocketResult(TEST_DESCRIPTOR);
        ZephyrTlsPeerInspectionFake_Reset();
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
        stream = (pinCount > 0U) ? SolidSyslogZephyrStream_CreatePinned(&config, pins, pinCount)
                                 : SolidSyslogZephyrStream_Create(&config);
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
    tls.PeerHostname = "collector.test";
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
    tls.PeerHostname = "collector.test";
    tls.VerifyPeerName = false;

    CHECK_TRUE(CreateAndOpen());

    CHECK_TRUE(ZephyrSocketFake_SetSockOptWasCalled(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
    POINTERS_EQUAL(nullptr, ZephyrSocketFake_SetSockOptPointer(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
    LONGS_EQUAL(0U, ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME));
    LONGS_EQUAL(0, ErrorHandlerFake_HandleCallCount());
}

TEST(SolidSyslogZephyrStreamTls, AStreamThatDeclaresNoPeerNameSaysThePeerIsUnnamedAndStillOpens)
{
    tls.PeerHostname = nullptr;
    tls.VerifyPeerName = true;

    CHECK_TRUE(CreateAndOpen());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_SERVER_NAME_NOT_SET
    );
}

TEST(SolidSyslogZephyrStreamTls, AStreamGivenNeitherTagsNorFingerprintsIsNotCreatedBecauseNothingCouldAuthoriseThePeer)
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

TEST(SolidSyslogZephyrStreamTls, AStreamGivenFingerprintsAndNoTagsIsCreated)
{
    tls.SecurityTags = nullptr;
    tls.SecurityTagCount = 0U;
    pins = fingerprints;
    pinCount = 1U;

    Create();

    CHECK_TRUE(stream != SolidSyslogNullStream_Get());
    LONGS_EQUAL(0U, ErrorHandlerFake_HandleCallCount());
}

TEST(SolidSyslogZephyrStreamTls, AStreamGivenACountAndNoFingerprintsIsNotCreated)
{
    pins = nullptr;
    pinCount = 1U;

    Create();

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), stream);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_MALFORMED
    );
}

TEST(SolidSyslogZephyrStreamTls, AStreamGivenAFingerprintListWithAHoleInItIsNotCreated)
{
    fingerprints[1] = nullptr;
    pins = fingerprints;
    pinCount = 2U;

    Create();

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), stream);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_MALFORMED
    );
}

TEST(SolidSyslogZephyrStreamTls, APinnedStreamGivenNoTlsBlockIsNotCreated)
{
    config.Tls = nullptr;

    stream = SolidSyslogZephyrStream_CreatePinned(&config, fingerprints, 1U);

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), stream);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_NULL_CONFIG
    );
}

TEST(SolidSyslogZephyrStreamTls, APinnedStreamGivenNoConfigIsNotCreated)
{
    stream = SolidSyslogZephyrStream_CreatePinned(nullptr, fingerprints, 1U);

    POINTERS_EQUAL(SolidSyslogNullStream_Get(), stream);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_NULL_CONFIG
    );
}

TEST(SolidSyslogZephyrStreamTls, APinnedStreamGivenNoFingerprintsIsAuthorisedByItsTagsAlone)
{
    stream = SolidSyslogZephyrStream_CreatePinned(&config, nullptr, 0U);

    CHECK_TRUE(stream != SolidSyslogNullStream_Get());
    LONGS_EQUAL(0U, ErrorHandlerFake_HandleCallCount());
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

TEST(SolidSyslogZephyrStreamTls, TagsZephyrRefusesFailTheOpenBeforeItConnects)
{
    ZephyrSocketFake_SetSetSockOptFailure(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST, ENOENT);

    CHECK_FALSE(CreateAndOpen());

    CHECK_SESSION_REFUSED_BEFORE_THE_CONNECT(ENOENT);
}

TEST(SolidSyslogZephyrStreamTls, AVerificationModeZephyrRefusesFailsTheOpenBeforeItConnects)
{
    ZephyrSocketFake_SetSetSockOptFailure(ZSOCK_SOL_TLS, ZSOCK_TLS_PEER_VERIFY, EINVAL);

    CHECK_FALSE(CreateAndOpen());

    CHECK_SESSION_REFUSED_BEFORE_THE_CONNECT(EINVAL);
}

TEST(SolidSyslogZephyrStreamTls, APeerNameZephyrRefusesFailsTheOpenBeforeItConnects)
{
    tls.PeerHostname = "collector.test";
    tls.VerifyPeerName = true;
    ZephyrSocketFake_SetSetSockOptFailure(ZSOCK_SOL_TLS, ZSOCK_TLS_HOSTNAME, EINVAL);

    CHECK_FALSE(CreateAndOpen());

    LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallCount());
    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_SERVER_NAME_NOT_APPLIED,
        EINVAL
    );
}

TEST(SolidSyslogZephyrStreamTls, AHandshakeZephyrAbandonsFailsTheOpenWithTheRefusalsDetail)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);
    ZephyrTlsPeerInspectionFake_SetDetail(SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_NAME_MISMATCHED);

    CHECK_FALSE(CreateAndOpen());

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_TLS_STREAM_HANDSHAKE_FAILED,
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_NAME_MISMATCHED,
        ECONNABORTED
    );
}

TEST(SolidSyslogZephyrStreamTls, AHandshakeZephyrAbandonsAgainInTheSameRunIsReportedOnce)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);
    CHECK_FALSE(CreateAndOpen());

    CHECK_FALSE(SolidSyslogStream_Open(stream, address));

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrStreamTls, TheSameAbandonedHandshakeIsReportedAgainAfterASessionInBetween)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);
    CHECK_FALSE(CreateAndOpen());
    ZephyrSocketFake_SetConnectResult(0, 0);
    CHECK_TRUE(SolidSyslogStream_Open(stream, address));
    SolidSyslogStream_Close(stream);
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);

    CHECK_FALSE(SolidSyslogStream_Open(stream, address));

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrStreamTls, AHandshakeFailureIsNotReportedAgainAfterASessionAbandonedAbove)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);
    CHECK_FALSE(CreateAndOpen());
    ZephyrSocketFake_SetConnectResult(0, 0);
    CHECK_TRUE(SolidSyslogStream_Open(stream, address));
    SolidSyslogStream_OpenAbandoned(stream);
    SolidSyslogStream_Close(stream);
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);

    CHECK_FALSE(SolidSyslogStream_Open(stream, address));

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogZephyrStreamTls, AStreamCreatedWhereOneFailedAHandshakeReportsItsOwn)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);
    CHECK_FALSE(CreateAndOpen());
    SolidSyslogZephyrStream_Destroy(stream);

    CHECK_FALSE(CreateAndOpen());

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogZephyrStreamTls, OpenHasTheRefusalWatchedOnItsSocketBeforeItConnects)
{
    CHECK_TRUE(CreateAndOpen());

    LONGS_EQUAL(1U, ZephyrTlsPeerInspectionFake_WatchCallCount());
    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrTlsPeerInspectionFake_LastWatchedSocket());
    LONGS_EQUAL(0U, ZephyrTlsPeerInspectionFake_ConnectCallsBeforeLastWatch());
}

TEST(SolidSyslogZephyrStreamTls, TheRefusalsDetailIsAskedForWithWhatWasFoundAgainstThePeer)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);
    ZephyrTlsPeerInspectionFake_SetVerdictFound(0x8U);

    CHECK_FALSE(CreateAndOpen());

    LONGS_EQUAL(0x8U, ZephyrTlsPeerInspectionFake_LastVerdictAskedAbout());
}

TEST(SolidSyslogZephyrStreamTls, EachOpenStartsWithNothingFoundAgainstThePeer)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);
    ZephyrTlsPeerInspectionFake_SetVerdictFound(0x8U);
    CHECK_FALSE(CreateAndOpen());

    CHECK_FALSE(SolidSyslogStream_Open(stream, address));

    LONGS_EQUAL(0U, ZephyrTlsPeerInspectionFake_VerdictAtLastWatch());
}

TEST(SolidSyslogZephyrStreamTls, AWatchZephyrRefusesFailsTheOpenBeforeItConnects)
{
    ZephyrTlsPeerInspectionFake_SetWatchResult(ENOPROTOOPT);

    CHECK_FALSE(CreateAndOpen());

    CHECK_SESSION_REFUSED_BEFORE_THE_CONNECT(ENOPROTOOPT);
}

TEST(SolidSyslogZephyrStreamTls, AFingerprintThatIsNotWellFormedFailsTheOpenBeforeItConnects)
{
    fingerprints[0] = "sha-256:00:01";
    pins = fingerprints;
    pinCount = 1U;

    CHECK_FALSE(CreateAndOpen());

    LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallCount());
    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_MALFORMED
    );
}

TEST(SolidSyslogZephyrStreamTls, ASha1FingerprintIsObjectedToAndTheStreamStillOpens)
{
    fingerprints[0] = "sha-1:00:01:02:03:04:05:06:07:08:09:0A:0B:0C:0D:0E:0F:10:11:12:13";
    pins = fingerprints;
    pinCount = 1U;

    CHECK_TRUE(CreateAndOpen());

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_SHA1
    );
}

TEST(SolidSyslogZephyrStreamTls, OpenAsksWhetherATrustAnchorIsRegisteredUnderItsTags)
{
    CHECK_TRUE(CreateAndOpen());

    POINTERS_EQUAL(tags, ZephyrTlsPeerInspectionFake_LastTagsAskedAbout());
    LONGS_EQUAL(2U, ZephyrTlsPeerInspectionFake_LastTagCountAskedAbout());
}

TEST(SolidSyslogZephyrStreamTls, APinnedPeerWithNoTrustAnchorIsVerifiedByTheInspectionAndNotByZephyr)
{
    ZephyrTlsPeerInspectionFake_SetAnchorRegistered(false);
    pins = fingerprints;
    pinCount = 2U;

    CHECK_TRUE(CreateAndOpen());

    LONGS_EQUAL(ZSOCK_TLS_PEER_VERIFY_OPTIONAL, ZephyrSocketFake_SetSockOptValue(ZSOCK_SOL_TLS, ZSOCK_TLS_PEER_VERIFY));
    CHECK_TRUE(ZephyrTlsPeerInspectionFake_InspectionAtLastWatch()->ChainWaived);
}

TEST(SolidSyslogZephyrStreamTls, TheInspectionIsHandedTheFingerprintsThePeerMayMatch)
{
    pins = fingerprints;
    pinCount = 2U;

    CHECK_TRUE(CreateAndOpen());

    POINTERS_EQUAL(fingerprints, ZephyrTlsPeerInspectionFake_InspectionAtLastWatch()->Fingerprints);
    LONGS_EQUAL(2U, ZephyrTlsPeerInspectionFake_InspectionAtLastWatch()->FingerprintCount);
    CHECK_FALSE(ZephyrTlsPeerInspectionFake_InspectionAtLastWatch()->ChainWaived);
}

TEST(SolidSyslogZephyrStreamTls, AStreamWithNoTagsHandsZephyrNoTagList)
{
    ZephyrTlsPeerInspectionFake_SetAnchorRegistered(false);
    tls.SecurityTags = nullptr;
    tls.SecurityTagCount = 0U;
    pins = fingerprints;
    pinCount = 1U;

    CHECK_TRUE(CreateAndOpen());

    CHECK_FALSE(ZephyrSocketFake_SetSockOptWasCalled(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST));
}

TEST(SolidSyslogZephyrStreamTls, AStreamWithNeitherATrustAnchorNorFingerprintsDoesNotConnect)
{
    ZephyrTlsPeerInspectionFake_SetAnchorRegistered(false);

    CHECK_FALSE(CreateAndOpen());

    LONGS_EQUAL(0U, ZephyrSocketFake_ConnectCallCount());
    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_TLS_STREAM_ERROR_NO_PEER_AUTHORISATION
    );
}

TEST(SolidSyslogZephyrStreamTls, AConnectionTheInspectionDidNotPassIsClosedWhereItAloneVerifiesThePeer)
{
    ZephyrTlsPeerInspectionFake_SetAnchorRegistered(false);
    ZephyrTlsPeerInspectionFake_SetPassed(false);
    pins = fingerprints;
    pinCount = 1U;

    CHECK_FALSE(CreateAndOpen());

    LONGS_EQUAL(1U, ZephyrSocketFake_ConnectCallCount());
    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_TLS_STREAM_HANDSHAKE_FAILED,
        SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED
    );
}

TEST(SolidSyslogZephyrStreamTls, APinnedConnectionTheInspectionDidNotPassIsClosedThoughZephyrVerifiedThePeer)
{
    ZephyrTlsPeerInspectionFake_SetPassed(false);
    pins = fingerprints;
    pinCount = 1U;

    CHECK_FALSE(CreateAndOpen());

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_TLS_STREAM_HANDSHAKE_FAILED,
        SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED
    );
}

TEST(SolidSyslogZephyrStreamTls, WhereZephyrVerifiesAPeerWithNoFingerprintsItsConnectionStandsWhateverTheInspectionSays)
{
    ZephyrTlsPeerInspectionFake_SetPassed(false);

    CHECK_TRUE(CreateAndOpen());
}

TEST(SolidSyslogZephyrStreamTls, AStreamsVersionIsTheOneItsIntegratorKeeps)
{
    tls.Version = FakeVersion;
    tls.VersionContext = TEST_VERSION_CONTEXT;
    FakeVersion_ReturnValue = 3U;
    Create();

    LONGS_EQUAL(3U, SolidSyslogStream_Version(stream));
    POINTERS_EQUAL(TEST_VERSION_CONTEXT, FakeVersion_LastContext);
}

TEST(SolidSyslogZephyrStreamTls, AStreamGivenNoVersionNeverMoves)
{
    Create();

    LONGS_EQUAL(0U, SolidSyslogStream_Version(stream));
}

TEST(SolidSyslogZephyrStreamTls, ACollectorThatRefusesTheConnectionIsReportedAsAConnectFailure)
{
    ZephyrSocketFake_SetConnectResult(-1, ECONNREFUSED);

    CHECK_FALSE(CreateAndOpen());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_REMOTE_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_REFUSED,
        ECONNREFUSED
    );
    LONGS_EQUAL(0U, ZephyrTlsPeerInspectionFake_DetailCallCount());
}

TEST(SolidSyslogZephyrStreamTls, APlainStreamAsksNothingOfTlsAndReportsAnAbortedConnectAsItsOwn)
{
    config.Tls = nullptr;
    ZephyrSocketFake_SetConnectResult(-1, ECONNABORTED);

    CHECK_FALSE(CreateAndOpen());

    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_STREAM_CONNECT_LOCAL_SEVERITY,
        &SolidSyslogZephyrStreamErrorSource,
        SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED,
        SOLIDSYSLOG_TCP_STREAM_ERROR_CONNECT_NOT_STARTED,
        ECONNABORTED
    );
    LONGS_EQUAL(0U, ZephyrTlsPeerInspectionFake_WatchCallCount());
    CHECK_FALSE(ZephyrSocketFake_SetSockOptWasCalled(ZSOCK_SOL_TLS, ZSOCK_TLS_SEC_TAG_LIST));
}

TEST(SolidSyslogZephyrStreamTls, AHandshakeThatRunsOutOfTimeIsReportedAsAHandshakeTimeout)
{
    ZephyrSocketFake_SetConnectResult(-1, EAGAIN);

    CHECK_FALSE(CreateAndOpen());

    CHECK_SOCKET_CLOSED_ONCE(TEST_DESCRIPTOR);
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogZephyrStreamTlsErrorSource,
        SOLIDSYSLOG_CAT_TLS_STREAM_HANDSHAKE_FAILED,
        SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_TIMEOUT,
        EAGAIN
    );
    LONGS_EQUAL(0U, ZephyrTlsPeerInspectionFake_DetailCallCount());
}
