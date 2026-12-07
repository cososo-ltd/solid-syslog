/* A test stand-in for Zephyr's <zephyr/net/tls_credentials.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ name, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_NET_TLS_CREDENTIALS_H_
#define ZEPHYR_FAKES_ZEPHYR_NET_TLS_CREDENTIALS_H_

#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef int sec_tag_t;

    /* A macro upstream. */
    enum
    {
        SEC_TAG_TLS_INVALID = -1
    };

    enum tls_credential_type
    {
        TLS_CREDENTIAL_NONE,
        TLS_CREDENTIAL_CA_CERTIFICATE,
        TLS_CREDENTIAL_PUBLIC_CERTIFICATE,
        TLS_CREDENTIAL_PRIVATE_KEY
    };

    int tls_credential_get(sec_tag_t tag, enum tls_credential_type type, void* cred, size_t* credlen);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_NET_TLS_CREDENTIALS_H_ */
