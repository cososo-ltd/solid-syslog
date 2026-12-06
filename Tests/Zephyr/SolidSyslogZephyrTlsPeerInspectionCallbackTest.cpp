#include "CppUTest/TestHarness.h"

#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

#include <cerrno>
#include <cstdint>
#include <cstring>

#include "ZephyrPsaFake.h"
#include "ZephyrSocketFake.h"
#include "ZephyrTlsCredentialsFake.h"
#include "SolidSyslogTlsFingerprint.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsPeerInspection.h"

static const int TEST_DESCRIPTOR = 7;
// What ZephyrPsaFake's hash comes to, and something it does not.
static const char* const TEST_MATCHING_SHA256 =
    "sha-256:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C";
static const char* const TEST_OTHER_SHA256 =
    "sha-256:00:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C";
static const char* const TEST_MATCHING_SHA1 = "sha-1:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C:5C";

// clang-format off
#define CHECK_REFUSAL_DETAIL(expected, flags)                                              \
    {                                                                                      \
        inspection.Found = (flags);                                                        \
        LONGS_EQUAL((expected), SolidSyslogZephyrTlsPeerInspection_Detail(&inspection));   \
    }
// clang-format on

extern "C"
{
    using VerifyCallback = int (*)(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrTlsPeerInspectionCallback)
{
    struct SolidSyslogZephyrTlsPeerInspection inspection = {};

    unsigned char                             der[3]          = {0x30, 0x01, 0x00};
    mbedtls_x509_crt                          certificate     = {};
    const char*                               fingerprints[2] = {TEST_MATCHING_SHA256, TEST_OTHER_SHA256};
    sec_tag_t                                 tags[2]         = {11, 12};

    void setup() override
    {
        ZephyrSocketFake_Reset();
        ZephyrPsaFake_Reset();
        ZephyrTlsCredentialsFake_Reset();
        certificate.raw.p   = der;
        certificate.raw.len = sizeof(der);
    }

    void Pin(const char* fingerprint)
    {
        fingerprints[0]             = fingerprint;
        inspection.Fingerprints     = fingerprints;
        inspection.FingerprintCount = 1U;
    }

    // What Zephyr's TLS library does for one certificate of the peer's chain.
    [[nodiscard]] int Verify(int depth, uint32_t flags)
    {
        auto callback = reinterpret_cast<VerifyCallback>(Registered().cb);
        return callback(Registered().ctx, &certificate, depth, &flags);
    }

    void Watch()
    {
        SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &inspection);
    }

    [[nodiscard]] static struct zsock_tls_cert_verify_cb Registered()
    {
        struct zsock_tls_cert_verify_cb registered = {};
        std::memcpy(
            &registered,
            ZephyrSocketFake_SetSockOptBytes(ZSOCK_SOL_TLS, ZSOCK_TLS_CERT_VERIFY_CALLBACK),
            sizeof(registered)
        );
        return registered;
    }
};

// clang-format on

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WatchRegistersAVerificationCallbackThatIsHandedTheInspection)
{
    LONGS_EQUAL(0, SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &inspection));

    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastSetSockOptSocket());
    LONGS_EQUAL(
        sizeof(struct zsock_tls_cert_verify_cb),
        ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_CERT_VERIFY_CALLBACK)
    );
    CHECK_TRUE(Registered().cb != nullptr);
    POINTERS_EQUAL(&inspection, Registered().ctx);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ACallbackZephyrWillNotTakeIsAnsweredWithItsErrno)
{
    ZephyrSocketFake_SetSetSockOptFailure(ZSOCK_SOL_TLS, ZSOCK_TLS_CERT_VERIFY_CALLBACK, ENOPROTOOPT);

    LONGS_EQUAL(ENOPROTOOPT, SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &inspection));
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, TheCallbackKeepsWhatZephyrFoundAndLeavesTheRefusalToZephyr)
{
    uint32_t flags = MBEDTLS_X509_BADCERT_NOT_TRUSTED;
    SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &inspection);
    auto callback = reinterpret_cast<VerifyCallback>(Registered().cb);

    LONGS_EQUAL(0, callback(Registered().ctx, nullptr, 0, &flags));

    LONGS_EQUAL(MBEDTLS_X509_BADCERT_NOT_TRUSTED, inspection.Found);
    LONGS_EQUAL(MBEDTLS_X509_BADCERT_NOT_TRUSTED, flags);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, TheVerdictGathersWhatIsFoundAgainstEveryCertificateOfTheChain)
{
    uint32_t issuerFlags = MBEDTLS_X509_BADCERT_EXPIRED;
    uint32_t peerFlags = MBEDTLS_X509_BADCERT_CN_MISMATCH;
    SolidSyslogZephyrTlsPeerInspection_Watch(TEST_DESCRIPTOR, &inspection);
    auto callback = reinterpret_cast<VerifyCallback>(Registered().cb);

    callback(Registered().ctx, nullptr, 1, &issuerFlags);
    callback(Registered().ctx, nullptr, 0, &peerFlags);

    LONGS_EQUAL(MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_CN_MISMATCH, inspection.Found);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ARefusalWithNothingFoundAgainstTheCertificateIsARejectedHandshake)
{
    CHECK_REFUSAL_DETAIL(SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED, 0U);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AChainThatReachesNoAnchorIsUntrusted)
{
    CHECK_REFUSAL_DETAIL(SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_UNTRUSTED, MBEDTLS_X509_BADCERT_NOT_TRUSTED);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AnExpiredCertificateIsNamedAsExpired)
{
    CHECK_REFUSAL_DETAIL(SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_EXPIRED, MBEDTLS_X509_BADCERT_EXPIRED);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ACertificateNotValidYetIsNamedAsNotYetValid)
{
    CHECK_REFUSAL_DETAIL(SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_NOT_YET_VALID, MBEDTLS_X509_BADCERT_FUTURE);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ACertificateForAnotherNameIsNamedAsMismatched)
{
    CHECK_REFUSAL_DETAIL(SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_NAME_MISMATCHED, MBEDTLS_X509_BADCERT_CN_MISMATCH);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, TheDatesACertificateCarriesAreNamedAheadOfANameThatDoesNotMatch)
{
    CHECK_REFUSAL_DETAIL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_EXPIRED,
        MBEDTLS_X509_BADCERT_CN_MISMATCH | MBEDTLS_X509_BADCERT_EXPIRED
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AChainThatReachesNoAnchorIsNamedAheadOfTheDatesTheCertificateCarries)
{
    CHECK_REFUSAL_DETAIL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_UNTRUSTED,
        MBEDTLS_X509_BADCERT_NOT_TRUSTED | MBEDTLS_X509_BADCERT_EXPIRED
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ACertificateNotValidYetIsNamedAheadOfANameThatDoesNotMatch)
{
    CHECK_REFUSAL_DETAIL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_NOT_YET_VALID,
        MBEDTLS_X509_BADCERT_CN_MISMATCH | MBEDTLS_X509_BADCERT_FUTURE
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AFaultTheUnitDoesNotNameIsUntrustedWhateverElseWasFound)
{
    CHECK_REFUSAL_DETAIL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_UNTRUSTED,
        MBEDTLS_X509_BADCERT_REVOKED | MBEDTLS_X509_BADCERT_CN_MISMATCH
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ABuildWithTheCallbackCanInspectAPeer)
{
    CHECK_TRUE(SolidSyslogZephyrTlsPeerInspection_IsAvailable());
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ATagHoldingACertificateAuthorityIsATrustAnchor)
{
    ZephyrTlsCredentialsFake_SetCaResult(12, -EFBIG);

    CHECK_TRUE(SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(tags, 2U));
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, TagsHoldingNoCertificateAuthorityAreNoTrustAnchor)
{
    CHECK_FALSE(SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(tags, 2U));

    LONGS_EQUAL(2U, ZephyrTlsCredentialsFake_GetCallCount());
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, TheStoreIsAskedWhatATagHoldsAndForNoneOfIt)
{
    (void) SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(tags, 1U);

    LONGS_EQUAL(TLS_CREDENTIAL_CA_CERTIFICATE, ZephyrTlsCredentialsFake_LastGetType());
    LONGS_EQUAL(0U, ZephyrTlsCredentialsFake_LastGetRoom());
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AStoreThatCannotSayIsTakenToHoldAnAnchorSoZephyrStillVerifies)
{
    ZephyrTlsCredentialsFake_SetCaResult(11, -EACCES);

    CHECK_TRUE(SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(tags, 1U));
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, NoTagsAreNoTrustAnchor)
{
    CHECK_FALSE(SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(nullptr, 0U));
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WatchStartsWithNothingFoundAndNothingPassed)
{
    inspection.Found = MBEDTLS_X509_BADCERT_EXPIRED;
    inspection.Passed = true;
    inspection.PinVerdict = SOLIDSYSLOG_TLS_AUTHORISATION_NO_MATCH;

    Watch();

    LONGS_EQUAL(0U, inspection.Found);
    CHECK_FALSE(inspection.Passed);
    LONGS_EQUAL(SOLIDSYSLOG_TLS_AUTHORISATION_MATCHED, inspection.PinVerdict);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ThePeersOwnCertificateWithNothingRefusingItPasses)
{
    Watch();

    LONGS_EQUAL(0, Verify(0, 0U));

    CHECK_TRUE(inspection.Passed);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AnIssuersCertificateDoesNotPassTheInspectionOnItsOwn)
{
    Watch();

    LONGS_EQUAL(0, Verify(1, 0U));

    CHECK_FALSE(inspection.Passed);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, APinnedPeerIsMatchedBySha256OverItsCertificateAsSent)
{
    Pin(TEST_MATCHING_SHA256);
    Watch();

    LONGS_EQUAL(0, Verify(0, 0U));

    LONGS_EQUAL(PSA_ALG_SHA_256, ZephyrPsaFake_LastHashComputeAlgorithm());
    POINTERS_EQUAL(der, ZephyrPsaFake_LastHashComputeInput());
    LONGS_EQUAL(sizeof(der), ZephyrPsaFake_LastHashComputeInputLength());
    CHECK_TRUE(inspection.Passed);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, APeerMatchingNoFingerprintIsRefusedAndNamedAsMismatched)
{
    Pin(TEST_OTHER_SHA256);
    Watch();

    LONGS_EQUAL(MBEDTLS_ERR_X509_FATAL_ERROR, Verify(0, 0U));

    CHECK_FALSE(inspection.Passed);
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_FINGERPRINT_MISMATCHED,
        SolidSyslogZephyrTlsPeerInspection_Detail(&inspection)
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AnyOneOfTheFingerprintsAuthorisesThePeer)
{
    fingerprints[0] = TEST_OTHER_SHA256;
    fingerprints[1] = TEST_MATCHING_SHA256;
    inspection.Fingerprints = fingerprints;
    inspection.FingerprintCount = 2U;
    Watch();

    LONGS_EQUAL(0, Verify(0, 0U));
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AFingerprintThatMatchesNothingIsNamedAheadOfAChainThatReachesNoAnchor)
{
    Pin(TEST_OTHER_SHA256);
    Watch();

    (void) Verify(0, MBEDTLS_X509_BADCERT_NOT_TRUSTED);

    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_FINGERPRINT_MISMATCHED,
        SolidSyslogZephyrTlsPeerInspection_Detail(&inspection)
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AHashTheBuildCannotComputeRefusesThePeerAndIsNamed)
{
    ZephyrPsaFake_SetHashComputeResult(PSA_ERROR_NOT_SUPPORTED);
    Pin(TEST_MATCHING_SHA256);
    Watch();

    LONGS_EQUAL(MBEDTLS_ERR_X509_FATAL_ERROR, Verify(0, 0U));

    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_DIGEST_UNAVAILABLE,
        SolidSyslogZephyrTlsPeerInspection_Detail(&inspection)
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, ASha1FingerprintIsMatchedBySha1)
{
    Pin(TEST_MATCHING_SHA1);
    Watch();

    LONGS_EQUAL(0, Verify(0, 0U));

    LONGS_EQUAL(PSA_ALG_SHA_1, ZephyrPsaFake_LastHashComputeAlgorithm());
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, AnIssuersCertificateIsNotMatchedAgainstTheFingerprints)
{
    Pin(TEST_OTHER_SHA256);
    Watch();

    LONGS_EQUAL(0, Verify(1, 0U));

    LONGS_EQUAL(0U, ZephyrPsaFake_HashComputeCallCount());
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WhereZephyrVerifiesTheChainAFaultIsLeftForZephyrToRefuse)
{
    Pin(TEST_MATCHING_SHA256);
    Watch();

    LONGS_EQUAL(0, Verify(0, MBEDTLS_X509_BADCERT_EXPIRED));
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WithTheChainWaivedAPinnedPeerNoAnchorVouchesForPasses)
{
    inspection.ChainWaived = true;
    Pin(TEST_MATCHING_SHA256);
    Watch();

    LONGS_EQUAL(0, Verify(0, MBEDTLS_X509_BADCERT_NOT_TRUSTED));

    CHECK_TRUE(inspection.Passed);
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WithTheChainWaivedAPinDoesNotExtendTheDatesACertificateCarries)
{
    inspection.ChainWaived = true;
    Pin(TEST_MATCHING_SHA256);
    Watch();

    LONGS_EQUAL(
        MBEDTLS_ERR_X509_FATAL_ERROR,
        Verify(0, MBEDTLS_X509_BADCERT_NOT_TRUSTED | MBEDTLS_X509_BADCERT_EXPIRED)
    );

    CHECK_FALSE(inspection.Passed);
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_EXPIRED,
        SolidSyslogZephyrTlsPeerInspection_Detail(&inspection)
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WithTheChainWaivedAPinDoesNotExcuseANameThatDoesNotMatch)
{
    inspection.ChainWaived = true;
    Pin(TEST_MATCHING_SHA256);
    Watch();

    LONGS_EQUAL(
        MBEDTLS_ERR_X509_FATAL_ERROR,
        Verify(0, MBEDTLS_X509_BADCERT_NOT_TRUSTED | MBEDTLS_X509_BADCERT_CN_MISMATCH)
    );

    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_NAME_MISMATCHED,
        SolidSyslogZephyrTlsPeerInspection_Detail(&inspection)
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WithTheChainWaivedAFaultInAnIssuerRefusesAtThePeersOwnCertificate)
{
    inspection.ChainWaived = true;
    Pin(TEST_MATCHING_SHA256);
    Watch();

    LONGS_EQUAL(0, Verify(1, MBEDTLS_X509_BADCERT_NOT_TRUSTED | MBEDTLS_X509_BADCERT_EXPIRED));
    LONGS_EQUAL(MBEDTLS_ERR_X509_FATAL_ERROR, Verify(0, 0U));
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WithTheChainWaivedAFingerprintThatMatchesNothingIsNamedAheadOfTheDates)
{
    inspection.ChainWaived = true;
    Pin(TEST_OTHER_SHA256);
    Watch();

    (void) Verify(1, MBEDTLS_X509_BADCERT_EXPIRED);
    (void) Verify(0, MBEDTLS_X509_BADCERT_NOT_TRUSTED);

    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_FINGERPRINT_MISMATCHED,
        SolidSyslogZephyrTlsPeerInspection_Detail(&inspection)
    );
}

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WithTheChainWaivedAPeerThatRejectsTheDeviceIsARejectedHandshake)
{
    inspection.ChainWaived = true;
    Pin(TEST_MATCHING_SHA256);
    Watch();

    (void) Verify(0, MBEDTLS_X509_BADCERT_NOT_TRUSTED);

    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED,
        SolidSyslogZephyrTlsPeerInspection_Detail(&inspection)
    );
}
