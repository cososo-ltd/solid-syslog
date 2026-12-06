#include "CppUTest/TestHarness.h"

#include <mbedtls/x509_crt.h>
#include <zephyr/net/socket.h>

#include <cerrno>
#include <cstdint>
#include <cstring>

#include "ZephyrSocketFake.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsPeerInspection.h"

static const int TEST_DESCRIPTOR = 7;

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

    void setup() override
    {
        ZephyrSocketFake_Reset();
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

TEST(SolidSyslogZephyrTlsPeerInspectionCallback, WatchRegistersAVerificationCallbackThatIsHandedTheVerdict)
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
