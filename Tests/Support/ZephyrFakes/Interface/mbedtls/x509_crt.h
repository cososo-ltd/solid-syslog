/* A test stand-in for Mbed TLS's <mbedtls/x509_crt.h>, as a Zephyr build
 * that has TLS sockets supplies it.
 *
 * It supplies what the adapters under Platform/Zephyr/ name and depends on no
 * SolidSyslog header. The subset can drift from the real header; the Zephyr
 * build of the BDD target compiles the same adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_MBEDTLS_X509_CRT_H_
#define ZEPHYR_FAKES_MBEDTLS_X509_CRT_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* Macros because they are macros upstream. */
/* NOLINTBEGIN(cppcoreguidelines-macro-to-enum,modernize-macro-to-enum) */
#define MBEDTLS_ERR_X509_FATAL_ERROR (-0x3000)
#define MBEDTLS_X509_BADCERT_EXPIRED 0x01
#define MBEDTLS_X509_BADCERT_REVOKED 0x02
#define MBEDTLS_X509_BADCERT_CN_MISMATCH 0x04
#define MBEDTLS_X509_BADCERT_NOT_TRUSTED 0x08
#define MBEDTLS_X509_BADCERT_FUTURE 0x0200

    /* NOLINTEND(cppcoreguidelines-macro-to-enum,modernize-macro-to-enum) */

    typedef struct mbedtls_x509_buf
    {
        int tag;
        size_t len;
        unsigned char* p;
    } mbedtls_x509_buf;

    /* The certificate as it was sent, DER encoded, is all the adapters read. */
    typedef struct mbedtls_x509_crt
    {
        mbedtls_x509_buf raw;
    } mbedtls_x509_crt;

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_MBEDTLS_X509_CRT_H_ */
