/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrTlsRefusal.h"

#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <mbedtls/x509_crt.h>
#include <zephyr/net/socket.h>

#include "SolidSyslogMacros.h"
#include "SolidSyslogTlsStreamErrors.h"

typedef int (*ZephyrTlsRefusalVerifyFunction)(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags);

SOLIDSYSLOG_STATIC_ASSERT(
    sizeof(ZephyrTlsRefusalVerifyFunction) == sizeof(void*),
    "a function pointer must fit where Zephyr keeps the callback"
);

static int ZephyrTlsRefusal_KeepVerdict(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags);

int SolidSyslogZephyrTlsRefusal_Watch(int fd, uint32_t* verdict)
{
    ZephyrTlsRefusalVerifyFunction function = ZephyrTlsRefusal_KeepVerdict;
    struct zsock_tls_cert_verify_cb callback = {.cb = NULL, .ctx = verdict};
    /* Zephyr takes the function as an object pointer, which C does not
     * convert a function pointer to. */
    (void) memcpy(&callback.cb, &function, sizeof(callback.cb));
    int rc = zsock_setsockopt(
        fd,
        ZSOCK_SOL_TLS,
        ZSOCK_TLS_CERT_VERIFY_CALLBACK,
        &callback,
        (net_socklen_t) sizeof(callback)
    );
    return (rc == 0) ? 0 : errno;
}

static int ZephyrTlsRefusal_KeepVerdict(void* context, mbedtls_x509_crt* certificate, int depth, uint32_t* flags)
{
    uint32_t* verdict = context;
    (void) certificate;
    (void) depth;
    *verdict |= *flags;
    return 0;
}

enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsRefusal_Detail(uint32_t verdict)
{
    enum SolidSyslogTlsStreamErrors detail = SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
    if ((verdict & (uint32_t) MBEDTLS_X509_BADCERT_EXPIRED) != 0U)
    {
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_EXPIRED;
    }
    else if ((verdict & (uint32_t) MBEDTLS_X509_BADCERT_FUTURE) != 0U)
    {
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_NOT_YET_VALID;
    }
    else if ((verdict & (uint32_t) MBEDTLS_X509_BADCERT_CN_MISMATCH) != 0U)
    {
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_NAME_MISMATCHED;
    }
    else if (verdict != 0U)
    {
        detail = SOLIDSYSLOG_TLS_STREAM_ERROR_PEER_CERTIFICATE_UNTRUSTED;
    }
    else
    {
        /* Rejected by the peer or the protocol; nothing found names it. */
    }
    return detail;
}
