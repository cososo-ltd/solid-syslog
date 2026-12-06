#ifndef ZEPHYRTLSCREDENTIALSFAKE_H
#define ZEPHYRTLSCREDENTIALSFAKE_H

#include <stddef.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* A stand-in for Zephyr's credential store, as far as asking it what a
     * tag holds. Every tag answers -ENOENT until told otherwise. */
    void ZephyrTlsCredentialsFake_Reset(void);

    /* What tls_credential_get answers for a certificate authority's
     * certificate under tag: Zephyr's negative errno, or zero. */
    void ZephyrTlsCredentialsFake_SetCaResult(int tag, int result);
    unsigned ZephyrTlsCredentialsFake_GetCallCount(void);
    /* How much room the last call said it had. */
    size_t ZephyrTlsCredentialsFake_LastGetRoom(void);
    /* The type the last call asked for. */
    int ZephyrTlsCredentialsFake_LastGetType(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRTLSCREDENTIALSFAKE_H */
