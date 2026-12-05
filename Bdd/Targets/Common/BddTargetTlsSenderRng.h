#ifndef BDDTARGETTLSSENDERRNG_H
#define BDDTARGETTLSSENDERRNG_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct mbedtls_ctr_drbg_context;

    /* The seeded CTR-DRBG this module owns, so the at-rest AES-256-GCM policy can
     * reuse it as its nonce source rather than standing up a second entropy /
     * DRBG pair on this resource-constrained demo target. Valid once Create has
     * run (InteractiveTask seeds it during Setup, before any `store file`
     * rebuild). Returns the address of the file-scope context whether or not
     * seeding succeeded. */
    struct mbedtls_ctr_drbg_context* BddTargetTlsSender_GetRng(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* BDDTARGETTLSSENDERRNG_H */
