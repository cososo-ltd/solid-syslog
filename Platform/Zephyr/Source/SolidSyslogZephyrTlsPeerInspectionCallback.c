/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrTlsPeerInspection.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION)

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/tls_credentials.h>

#include "SolidSyslogMacros.h"
#include "SolidSyslogTlsFingerprint.h"
#include "SolidSyslogTlsStreamErrors.h"

SOLIDSYSLOG_STATIC_ASSERT(
    sizeof(void (*)(void)) == sizeof(void*),
    "a function pointer must fit where Zephyr keeps the callback"
);

enum
{
    ZEPHYR_TLS_PEER_INSPECTION_PEERS_OWN_DEPTH = 0
};

static bool ZephyrTlsPeerInspection_TagHoldsAnchor(sec_tag_t tag);
static int ZephyrTlsPeerInspection_Inspect(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags);
static bool ZephyrTlsPeerInspection_PeerPasses(
    struct SolidSyslogZephyrTlsPeerInspection* inspection,
    mbedtls_x509_crt* certificate
);
static enum SolidSyslogTlsAuthorisation ZephyrTlsPeerInspection_MatchFingerprints(
    const struct SolidSyslogZephyrTlsPeerInspection* inspection,
    mbedtls_x509_crt* certificate
);
static bool ZephyrTlsPeerInspection_Digest(
    void* context,
    enum SolidSyslogTlsHashAlgorithm algorithm,
    uint8_t* digest,
    size_t* length
);
static inline uint32_t ZephyrTlsPeerInspection_FaultsThatRefuse(
    const struct SolidSyslogZephyrTlsPeerInspection* inspection
);
static enum SolidSyslogTlsStreamErrors ZephyrTlsPeerInspection_DetailForFaults(uint32_t verdict);
static inline bool ZephyrTlsPeerInspection_HasUnnamedFault(uint32_t verdict);

bool SolidSyslogZephyrTlsPeerInspection_IsAvailable(void)
{
    return true;
}

bool SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(const sec_tag_t* tags, size_t count)
{
    bool registered = false;
    for (size_t index = 0U; !registered && (index < count); index++)
    {
        registered = ZephyrTlsPeerInspection_TagHoldsAnchor(tags[index]);
    }
    return registered;
}

/* Asked with no room for it, the store says a certificate is too big where
 * there is one and that there is none where there is not. Any other answer
 * is taken as an anchor, so Zephyr is still asked to verify the peer. */
static bool ZephyrTlsPeerInspection_TagHoldsAnchor(sec_tag_t tag)
{
    size_t room = 0U;
    return tls_credential_get(tag, TLS_CREDENTIAL_CA_CERTIFICATE, NULL, &room) != -ENOENT;
}

int SolidSyslogZephyrTlsPeerInspection_Watch(int fd, struct SolidSyslogZephyrTlsPeerInspection* inspection)
{
    int (*function)(void*, mbedtls_x509_crt*, int, uint32_t*) = ZephyrTlsPeerInspection_Inspect;
    struct zsock_tls_cert_verify_cb callback = {.cb = NULL, .ctx = inspection};
    inspection->Found = 0U;
    inspection->Passed = false;
    inspection->PinVerdict = SOLIDSYSLOG_TLS_AUTHORISATION_MATCHED;
    /* Zephyr takes the function as an object pointer, which C does not
     * convert a function pointer to. */
    (void) memcpy((void*) &callback.cb, (const void*) &function, sizeof(callback.cb));
    int rc = zsock_setsockopt(
        fd,
        ZSOCK_SOL_TLS,
        ZSOCK_TLS_CERT_VERIFY_CALLBACK,
        &callback,
        (net_socklen_t) sizeof(callback)
    );
    return (rc == 0) ? 0 : errno;
}

/* Zephyr calls this for each certificate of the peer's chain, the peer's own
 * last. What it found is kept as it goes and the peer is judged once, at its
 * own certificate, so the fault named does not depend on where in the chain
 * it lay. */
/* NOLINTBEGIN(readability-non-const-parameter) -- the signature is the one Zephyr's TLS library calls a verification callback through. */
/* cppcheck-suppress constParameterCallback -- the same. */
static int ZephyrTlsPeerInspection_Inspect(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags)
{
    struct SolidSyslogZephyrTlsPeerInspection* inspection = context;
    int verdict = 0;
    inspection->Found |= *flags;
    if (depth == (int) ZEPHYR_TLS_PEER_INSPECTION_PEERS_OWN_DEPTH)
    {
        inspection->Passed = ZephyrTlsPeerInspection_PeerPasses(inspection, certificate);
        verdict = inspection->Passed ? 0 : MBEDTLS_ERR_X509_FATAL_ERROR;
    }
    return verdict;
}

/* NOLINTEND(readability-non-const-parameter) */

static bool ZephyrTlsPeerInspection_PeerPasses(
    struct SolidSyslogZephyrTlsPeerInspection* inspection,
    mbedtls_x509_crt* certificate
)
{
    if (inspection->FingerprintCount > 0U)
    {
        inspection->PinVerdict = ZephyrTlsPeerInspection_MatchFingerprints(inspection, certificate);
    }
    return (inspection->PinVerdict == SOLIDSYSLOG_TLS_AUTHORISATION_MATCHED) &&
           (ZephyrTlsPeerInspection_FaultsThatRefuse(inspection) == 0U);
}

static enum SolidSyslogTlsAuthorisation ZephyrTlsPeerInspection_MatchFingerprints(
    const struct SolidSyslogZephyrTlsPeerInspection* inspection,
    mbedtls_x509_crt* certificate
)
{
    return SolidSyslogTlsFingerprint_Authorise(
        inspection->Fingerprints,
        inspection->FingerprintCount,
        ZephyrTlsPeerInspection_Digest,
        certificate
    );
}

/* A fingerprint is over the certificate as the peer sent it. */
static bool ZephyrTlsPeerInspection_Digest(
    void* context,
    enum SolidSyslogTlsHashAlgorithm algorithm,
    uint8_t* digest,
    size_t* length
)
{
    const mbedtls_x509_crt* certificate = context;
    psa_algorithm_t hash = (algorithm == SOLIDSYSLOG_TLS_HASH_SHA1) ? PSA_ALG_SHA_1 : PSA_ALG_SHA_256;
    psa_status_t status = psa_hash_compute(
        hash,
        certificate->raw.p,
        certificate->raw.len,
        digest,
        (size_t) SOLIDSYSLOG_TLS_FINGERPRINT_DIGEST_MAX,
        length
    );
    return status == PSA_SUCCESS;
}

/* What the inspection itself refuses for. Where Zephyr verifies the chain it
 * refuses for whatever it found, and nothing is left to do here. Where the
 * chain is waived, a chain no anchor vouches for is the one thing excused. */
static inline uint32_t ZephyrTlsPeerInspection_FaultsThatRefuse(
    const struct SolidSyslogZephyrTlsPeerInspection* inspection
)
{
    return inspection->ChainWaived ? (inspection->Found & ~(uint32_t) MBEDTLS_X509_BADCERT_NOT_TRUSTED) : 0U;
}

/* A fingerprint that could not be checked or that matched nothing is named
 * ahead of anything found against the chain. */
enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsPeerInspection_Detail(
    const struct SolidSyslogZephyrTlsPeerInspection* inspection
)
{
    enum SolidSyslogTlsStreamErrors detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_FINGERPRINT_MISMATCHED;
    if (inspection->PinVerdict == SOLIDSYSLOG_TLS_AUTHORISATION_MATCHED)
    {
        uint32_t excused = inspection->ChainWaived ? (uint32_t) MBEDTLS_X509_BADCERT_NOT_TRUSTED : 0U;
        detail = ZephyrTlsPeerInspection_DetailForFaults(inspection->Found & ~excused);
    }
    else if (inspection->PinVerdict == SOLIDSYSLOG_TLS_AUTHORISATION_DIGEST_UNAVAILABLE)
    {
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_FINGERPRINT_DIGEST_UNAVAILABLE;
    }
    else
    {
        /* matched nothing */
    }
    return detail;
}

/* What was found accumulates, so a compound verdict resolves by precedence:
 * an untrusted chain ahead of anything the certificate says about itself,
 * because a certificate no anchor vouches for is not made acceptable by the
 * dates it carries; and the dates ahead of the name. */
static enum SolidSyslogTlsStreamErrors ZephyrTlsPeerInspection_DetailForFaults(uint32_t verdict)
{
    enum SolidSyslogTlsStreamErrors detail = SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
    if (verdict == 0U)
    {
        /* Rejected by the peer or the protocol; nothing found names it. */
    }
    else if (ZephyrTlsPeerInspection_HasUnnamedFault(verdict))
    {
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_UNTRUSTED;
    }
    else if ((verdict & (uint32_t) MBEDTLS_X509_BADCERT_EXPIRED) != 0U)
    {
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_EXPIRED;
    }
    else if ((verdict & (uint32_t) MBEDTLS_X509_BADCERT_FUTURE) != 0U)
    {
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_NOT_YET_VALID;
    }
    else
    {
        /* A named fault is set and the dates are not, so this is it. */
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_NAME_MISMATCHED;
    }
    return detail;
}

/* Every fault the cascade above does not name. A certificate that fails for
 * one of them is untrusted whichever it is, and the integrator's next step -
 * replace the certificate, not the network - is the same. */
static inline bool ZephyrTlsPeerInspection_HasUnnamedFault(uint32_t verdict)
{
    const uint32_t named = (uint32_t) MBEDTLS_X509_BADCERT_CN_MISMATCH | (uint32_t) MBEDTLS_X509_BADCERT_EXPIRED |
                           (uint32_t) MBEDTLS_X509_BADCERT_FUTURE;
    return (verdict & ~named) != 0U;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION */
