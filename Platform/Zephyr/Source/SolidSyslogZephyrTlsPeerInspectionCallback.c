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
#include <zephyr/net/socket.h>

#include "SolidSyslogMacros.h"
#include "SolidSyslogTlsStreamErrors.h"

SOLIDSYSLOG_STATIC_ASSERT(
    sizeof(void (*)(void)) == sizeof(void*),
    "a function pointer must fit where Zephyr keeps the callback"
);

static int ZephyrTlsPeerInspection_KeepVerdict(
    void* context,
    mbedtls_x509_crt* certificate,
    int depth,
    uint32_t* flags
);
static inline bool ZephyrTlsPeerInspection_HasUnnamedFault(uint32_t verdict);

int SolidSyslogZephyrTlsPeerInspection_Watch(int fd, struct SolidSyslogZephyrTlsPeerInspection* inspection)
{
    int (*function)(void*, mbedtls_x509_crt*, int, uint32_t*) = ZephyrTlsPeerInspection_KeepVerdict;
    struct zsock_tls_cert_verify_cb callback = {.cb = NULL, .ctx = inspection};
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

/* NOLINTBEGIN(readability-non-const-parameter) -- the signature is the one Zephyr's TLS library calls a verification callback through. */
/* cppcheck-suppress constParameterCallback -- the same. */
static int ZephyrTlsPeerInspection_KeepVerdict(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags)
{
    struct SolidSyslogZephyrTlsPeerInspection* inspection = context;
    (void) certificate;
    (void) depth;
    inspection->Found |= *flags;
    return 0;
}

/* NOLINTEND(readability-non-const-parameter) */

/* What was found accumulates, so a compound verdict resolves by precedence:
 * an untrusted chain ahead of anything the certificate says about itself,
 * because a certificate no anchor vouches for is not made acceptable by the
 * dates it carries; and the dates ahead of the name. */
enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsPeerInspection_Detail(
    const struct SolidSyslogZephyrTlsPeerInspection* inspection
)
{
    uint32_t verdict = inspection->Found;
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
