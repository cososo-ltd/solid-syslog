/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  AES-256-GCM confidentiality-and-integrity SecurityPolicy through PSA
 *  Crypto, for a store that must encrypt records at rest. */
#ifndef SOLIDSYSLOGZEPHYRAESGCMPOLICY_H
#define SOLIDSYSLOGZEPHYRAESGCMPOLICY_H

#include <psa/crypto.h>

#include "SolidSyslogExternC.h"

struct SolidSyslogSecurityPolicy;

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogZephyrAesGcmPolicyConfig
    {
        psa_key_id_t Key; /**< The key PSA holds. The type is PSA's own, passed through as it stands. */
    };

    /** Draw an AES-GCM policy from the pool. Bad config or an exhausted pool
     *  falls back to the shared NullSecurityPolicy. */
    struct SolidSyslogSecurityPolicy* SolidSyslogZephyrAesGcmPolicy_Create(
        const struct SolidSyslogZephyrAesGcmPolicyConfig* config
    );
    /** Release the pool slot. The key is PSA's and is left as it is. */
    void SolidSyslogZephyrAesGcmPolicy_Destroy(struct SolidSyslogSecurityPolicy * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRAESGCMPOLICY_H */
