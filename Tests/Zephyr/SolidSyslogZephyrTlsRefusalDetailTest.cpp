#include "CppUTest/TestHarness.h"

#include <mbedtls/x509_crt.h>
#include <zephyr/net/socket.h>

#include <cerrno>
#include <cstdint>
#include <cstring>

#include "ZephyrSocketFake.h"
#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsRefusal.h"

static const int TEST_DESCRIPTOR = 7;

extern "C"
{
    using VerifyCallback = int (*)(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags);
}

// clang-format off
TEST_GROUP(SolidSyslogZephyrTlsRefusalDetail)
{
    uint32_t verdict = 0U;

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

TEST(SolidSyslogZephyrTlsRefusalDetail, WatchRegistersAVerificationCallbackThatIsHandedTheVerdict)
{
    LONGS_EQUAL(0, SolidSyslogZephyrTlsRefusal_Watch(TEST_DESCRIPTOR, &verdict));

    LONGS_EQUAL(TEST_DESCRIPTOR, ZephyrSocketFake_LastSetSockOptSocket());
    LONGS_EQUAL(
        sizeof(struct zsock_tls_cert_verify_cb),
        ZephyrSocketFake_SetSockOptSize(ZSOCK_SOL_TLS, ZSOCK_TLS_CERT_VERIFY_CALLBACK)
    );
    CHECK_TRUE(Registered().cb != nullptr);
    POINTERS_EQUAL(&verdict, Registered().ctx);
}

TEST(SolidSyslogZephyrTlsRefusalDetail, ACallbackZephyrWillNotTakeIsAnsweredWithItsErrno)
{
    ZephyrSocketFake_SetSetSockOptFailure(ZSOCK_SOL_TLS, ZSOCK_TLS_CERT_VERIFY_CALLBACK, ENOPROTOOPT);

    LONGS_EQUAL(ENOPROTOOPT, SolidSyslogZephyrTlsRefusal_Watch(TEST_DESCRIPTOR, &verdict));
}

TEST(SolidSyslogZephyrTlsRefusalDetail, TheCallbackKeepsWhatZephyrFoundAndLeavesTheRefusalToZephyr)
{
    uint32_t flags = MBEDTLS_X509_BADCERT_NOT_TRUSTED;
    SolidSyslogZephyrTlsRefusal_Watch(TEST_DESCRIPTOR, &verdict);
    auto callback = reinterpret_cast<VerifyCallback>(Registered().cb);

    LONGS_EQUAL(0, callback(Registered().ctx, nullptr, 0, &flags));

    LONGS_EQUAL(MBEDTLS_X509_BADCERT_NOT_TRUSTED, verdict);
    LONGS_EQUAL(MBEDTLS_X509_BADCERT_NOT_TRUSTED, flags);
}

TEST(SolidSyslogZephyrTlsRefusalDetail, TheVerdictGathersWhatIsFoundAgainstEveryCertificateOfTheChain)
{
    uint32_t issuerFlags = MBEDTLS_X509_BADCERT_EXPIRED;
    uint32_t peerFlags = MBEDTLS_X509_BADCERT_CN_MISMATCH;
    SolidSyslogZephyrTlsRefusal_Watch(TEST_DESCRIPTOR, &verdict);
    auto callback = reinterpret_cast<VerifyCallback>(Registered().cb);

    callback(Registered().ctx, nullptr, 1, &issuerFlags);
    callback(Registered().ctx, nullptr, 0, &peerFlags);

    LONGS_EQUAL(MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_CN_MISMATCH, verdict);
}

TEST(SolidSyslogZephyrTlsRefusalDetail, ARefusalWithNothingFoundAgainstTheCertificateIsARejectedHandshake)
{
    LONGS_EQUAL(SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED, SolidSyslogZephyrTlsRefusal_Detail(0U));
}

TEST(SolidSyslogZephyrTlsRefusalDetail, AChainThatReachesNoAnchorIsUntrusted)
{
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_UNTRUSTED,
        SolidSyslogZephyrTlsRefusal_Detail(MBEDTLS_X509_BADCERT_NOT_TRUSTED)
    );
}

TEST(SolidSyslogZephyrTlsRefusalDetail, AnExpiredCertificateIsNamedAsExpired)
{
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_EXPIRED,
        SolidSyslogZephyrTlsRefusal_Detail(MBEDTLS_X509_BADCERT_EXPIRED)
    );
}

TEST(SolidSyslogZephyrTlsRefusalDetail, ACertificateNotValidYetIsNamedAsNotYetValid)
{
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_NOT_YET_VALID,
        SolidSyslogZephyrTlsRefusal_Detail(MBEDTLS_X509_BADCERT_FUTURE)
    );
}

TEST(SolidSyslogZephyrTlsRefusalDetail, ACertificateForAnotherNameIsNamedAsMismatched)
{
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_NAME_MISMATCHED,
        SolidSyslogZephyrTlsRefusal_Detail(MBEDTLS_X509_BADCERT_CN_MISMATCH)
    );
}

TEST(SolidSyslogZephyrTlsRefusalDetail, TheDatesACertificateCarriesAreNamedAheadOfANameThatDoesNotMatch)
{
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_EXPIRED,
        SolidSyslogZephyrTlsRefusal_Detail(MBEDTLS_X509_BADCERT_CN_MISMATCH | MBEDTLS_X509_BADCERT_EXPIRED)
    );
}

TEST(SolidSyslogZephyrTlsRefusalDetail, AChainThatReachesNoAnchorIsNamedAheadOfTheDatesTheCertificateCarries)
{
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_UNTRUSTED,
        SolidSyslogZephyrTlsRefusal_Detail(MBEDTLS_X509_BADCERT_NOT_TRUSTED | MBEDTLS_X509_BADCERT_EXPIRED)
    );
}

TEST(SolidSyslogZephyrTlsRefusalDetail, ACertificateNotValidYetIsNamedAheadOfANameThatDoesNotMatch)
{
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_NOT_YET_VALID,
        SolidSyslogZephyrTlsRefusal_Detail(MBEDTLS_X509_BADCERT_CN_MISMATCH | MBEDTLS_X509_BADCERT_FUTURE)
    );
}

TEST(SolidSyslogZephyrTlsRefusalDetail, AFaultTheUnitDoesNotNameIsUntrustedWhateverElseWasFound)
{
    LONGS_EQUAL(
        SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_UNTRUSTED,
        SolidSyslogZephyrTlsRefusal_Detail(MBEDTLS_X509_BADCERT_REVOKED | MBEDTLS_X509_BADCERT_CN_MISMATCH)
    );
}
