/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  HMAC-SHA256 integrity SecurityPolicy through PSA Crypto, for a store that
 *  must detect tampering of records at rest (authentication only, no
 *  confidentiality). */
#ifndef SOLIDSYSLOGZEPHYRHMACSHA256POLICY_H
#define SOLIDSYSLOGZEPHYRHMACSHA256POLICY_H

#include <psa/crypto.h>

#include "SolidSyslogExternC.h"

struct SolidSyslogSecurityPolicy;

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogZephyrHmacSha256PolicyConfig
    {
        psa_key_id_t Key; /**< The key PSA holds. The type is PSA's own, passed through as it stands. */
    };

    /** Draw an HMAC policy from the pool. Bad config or an exhausted pool
     *  falls back to the shared NullSecurityPolicy. */
    struct SolidSyslogSecurityPolicy* SolidSyslogZephyrHmacSha256Policy_Create(
        const struct SolidSyslogZephyrHmacSha256PolicyConfig* config
    );
    /** Release the pool slot. The key is PSA's and is left as it is. */
    void SolidSyslogZephyrHmacSha256Policy_Destroy(struct SolidSyslogSecurityPolicy * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRHMACSHA256POLICY_H */
