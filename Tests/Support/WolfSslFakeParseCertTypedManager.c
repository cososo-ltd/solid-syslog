/* wc_ParseCert as wolfSSL declares it from 5.9.6. */
#include "WolfSslFakeParseCert.h"

#ifndef WOLFSSL_USER_SETTINGS
#include <wolfssl/options.h>
#endif
#include <wolfssl/version.h>
#include <wolfssl/wolfcrypt/asn_public.h>
#include <wolfssl/wolfcrypt/settings.h>

#if (LIBWOLFSSL_VERSION_HEX >= WOLFSSLFAKE_TYPED_MANAGER_RELEASE)

int wc_ParseCert(struct DecodedCert* cert, int type, int verify, WOLFSSL_CERT_MANAGER* cm)
{
    (void) cert;
    return WolfSslFake_RecordParseCert(type, verify, cm);
}

#endif /* LIBWOLFSSL_VERSION_HEX */
