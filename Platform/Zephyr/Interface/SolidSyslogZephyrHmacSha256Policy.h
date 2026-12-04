/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  HMAC-SHA256 integrity SecurityPolicy through PSA Crypto, for a store that
 *  must detect tampering of records at rest (authentication only, no
 *  confidentiality).
 *
 *  - Seal has PSA compute the MAC of the whole record content under the key
 *    and write the 32-byte tag into the record trailer. A seal PSA refuses
 *    fails, and nothing is stored.
 *  - Open has PSA verify the trailer against the content. A tag PSA finds
 *    wrong is the expected rejection and is not reported. Any other refusal
 *    reaches no verdict, and is reported.
 *
 *  The key stays in PSA. The policy holds its id and never reads the key, and
 *  it never calls psa_crypto_init: PSA must be started before the first
 *  record is sealed. A fault carries PSA's status as its native code, and a
 *  key PSA does not hold is reported as unavailable. */
#ifndef SOLIDSYSLOGZEPHYRHMACSHA256POLICY_H
#define SOLIDSYSLOGZEPHYRHMACSHA256POLICY_H

#include <psa/crypto.h>

#include "SolidSyslogExternC.h"

struct SolidSyslogSecurityPolicy;

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogZephyrHmacSha256PolicyConfig
    {
        /** The key, which PSA holds: an HMAC key that permits PSA_ALG_HMAC(PSA_ALG_SHA_256) for
         *  signing and verifying a message. The type is PSA's own, passed through as it stands.
         *  PSA_KEY_ID_NULL is bad config. */
        psa_key_id_t Key;
    };

    /** Draw an HMAC policy from the pool. Bad config (NULL, or no key id) or an
     *  exhausted pool falls back to the shared NullSecurityPolicy. */
    struct SolidSyslogSecurityPolicy* SolidSyslogZephyrHmacSha256Policy_Create(
        const struct SolidSyslogZephyrHmacSha256PolicyConfig* config
    );
    /** Release the pool slot. The key is PSA's and is left as it is. */
    void SolidSyslogZephyrHmacSha256Policy_Destroy(struct SolidSyslogSecurityPolicy * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRHMACSHA256POLICY_H */
