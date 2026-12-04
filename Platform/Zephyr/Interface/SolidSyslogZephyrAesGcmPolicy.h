/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  AES-256-GCM confidentiality-and-integrity SecurityPolicy through PSA
 *  Crypto, for a store that must encrypt records at rest.
 *
 *  - Seal has PSA draw a fresh 12-byte nonce into the record trailer and
 *    encrypt the body (Content past HeaderLength) under the key, with the
 *    header as associated data. The ciphertext replaces the body and the tag
 *    follows the nonce in the trailer. A seal PSA refuses fails, and nothing
 *    is stored.
 *  - Open has PSA decrypt the body and verify the tag over the header and the
 *    ciphertext. A record PSA finds altered is the expected rejection and is
 *    not reported. Any other refusal reaches no verdict, and is reported.
 *
 *  PSA is given separate input and output buffers, so each policy keeps one of
 *  SOLIDSYSLOG_MAX_MESSAGE_SIZE and sixteen bytes in its pool slot. A body
 *  longer than SOLIDSYSLOG_MAX_MESSAGE_SIZE is not sealed, and one offered to
 *  Open is rejected.
 *
 *  The key stays in PSA. The policy holds its id and never reads the key, and
 *  it never calls psa_crypto_init: PSA must be started before the first
 *  record is sealed. A fault carries PSA's status as its native code, and a
 *  key PSA does not hold is reported as unavailable. */
#ifndef SOLIDSYSLOGZEPHYRAESGCMPOLICY_H
#define SOLIDSYSLOGZEPHYRAESGCMPOLICY_H

#include <psa/crypto.h>

#include "SolidSyslogExternC.h"

struct SolidSyslogSecurityPolicy;

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogZephyrAesGcmPolicyConfig
    {
        /** The key, which PSA holds: a 256-bit AES key that permits PSA_ALG_GCM for encrypting and
         *  decrypting. The type is PSA's own, passed through as it stands. PSA_KEY_ID_NULL is bad
         *  config. */
        psa_key_id_t Key;
    };

    /** Draw an AES-GCM policy from the pool. Bad config (NULL, or no key id) or
     *  an exhausted pool falls back to the shared NullSecurityPolicy. */
    struct SolidSyslogSecurityPolicy* SolidSyslogZephyrAesGcmPolicy_Create(
        const struct SolidSyslogZephyrAesGcmPolicyConfig* config
    );
    /** Release the pool slot. The key is PSA's and is left as it is. */
    void SolidSyslogZephyrAesGcmPolicy_Destroy(struct SolidSyslogSecurityPolicy * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRAESGCMPOLICY_H */
