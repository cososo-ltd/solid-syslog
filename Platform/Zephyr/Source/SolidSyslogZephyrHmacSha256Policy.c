/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrHmacSha256Policy.h"

#include <psa/crypto.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogSecurityPolicyCategories.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogZephyrHmacSha256PolicyErrors.h"
#include "SolidSyslogZephyrHmacSha256PolicyPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrHmacSha256PolicyErrorSource = {
    "ZephyrHmacSha256Policy",
    SolidSyslogHmacSha256PolicyErrors_Name
};

enum
{
    HMAC_SHA256_TAG_SIZE = 32
};

static inline struct SolidSyslogZephyrHmacSha256Policy* ZephyrHmacSha256Policy_SelfFromBase(
    struct SolidSyslogSecurityPolicy* base
);
static bool ZephyrHmacSha256Policy_SealRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
);
static void ZephyrHmacSha256Policy_ReportFault(
    struct SolidSyslogZephyrHmacSha256Policy* self,
    uint16_t failureCategory,
    psa_status_t status
);
static enum SolidSyslogSecurityPolicyOpenResult ZephyrHmacSha256Policy_OpenRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
);

void SolidSyslogZephyrHmacSha256Policy_Initialise(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogZephyrHmacSha256PolicyConfig* config
)
{
    struct SolidSyslogZephyrHmacSha256Policy* self = ZephyrHmacSha256Policy_SelfFromBase(base);
    self->Base.TrailerSize = HMAC_SHA256_TAG_SIZE;
    self->Base.SealRecord = ZephyrHmacSha256Policy_SealRecord;
    self->Base.OpenRecord = ZephyrHmacSha256Policy_OpenRecord;
    self->Config = *config;
    self->FaultReported = false;
}

void SolidSyslogZephyrHmacSha256Policy_Cleanup(struct SolidSyslogSecurityPolicy* base)
{
    (void) base;
}

static inline struct SolidSyslogZephyrHmacSha256Policy* ZephyrHmacSha256Policy_SelfFromBase(
    struct SolidSyslogSecurityPolicy* base
)
{
    /* Base is the first member of the instance struct - see Private.h. */
    return (struct SolidSyslogZephyrHmacSha256Policy*) base;
}

static bool ZephyrHmacSha256Policy_SealRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
)
{
    struct SolidSyslogZephyrHmacSha256Policy* self = ZephyrHmacSha256Policy_SelfFromBase(base);
    size_t tagLength = 0U;
    psa_status_t status = psa_mac_compute(
        self->Config.Key,
        PSA_ALG_HMAC(PSA_ALG_SHA_256),
        record->Content,
        record->ContentLength,
        record->Trailer,
        HMAC_SHA256_TAG_SIZE,
        &tagLength
    );
    bool sealed = (status == PSA_SUCCESS);
    if (sealed)
    {
        self->FaultReported = false;
    }
    else
    {
        ZephyrHmacSha256Policy_ReportFault(self, SOLIDSYSLOG_CAT_SECURITY_POLICY_SEAL_FAILED, status);
    }
    return sealed;
}

/* The first fault in a run is the one reported. PSA answers
 * PSA_ERROR_INVALID_HANDLE for a key it does not hold. */
static void ZephyrHmacSha256Policy_ReportFault(
    struct SolidSyslogZephyrHmacSha256Policy* self,
    uint16_t failureCategory,
    psa_status_t status
)
{
    if (!self->FaultReported)
    {
        if (status == PSA_ERROR_INVALID_HANDLE)
        {
            ZephyrHmacSha256Policy_ReportStatus(
                SOLIDSYSLOG_CAT_SECURITY_POLICY_KEY_UNAVAILABLE,
                SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_KEY_UNAVAILABLE,
                status
            );
        }
        else
        {
            ZephyrHmacSha256Policy_ReportStatus(
                failureCategory,
                SOLIDSYSLOG_HMAC_SHA256_POLICY_ERROR_HMAC_FAILED,
                status
            );
        }
        self->FaultReported = true;
    }
}

static enum SolidSyslogSecurityPolicyOpenResult ZephyrHmacSha256Policy_OpenRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
)
{
    struct SolidSyslogZephyrHmacSha256Policy* self = ZephyrHmacSha256Policy_SelfFromBase(base);
    psa_status_t status = psa_mac_verify(
        self->Config.Key,
        PSA_ALG_HMAC(PSA_ALG_SHA_256),
        record->Content,
        record->ContentLength,
        record->Trailer,
        HMAC_SHA256_TAG_SIZE
    );
    enum SolidSyslogSecurityPolicyOpenResult result = SOLIDSYSLOG_SECURITY_POLICY_OPEN_COULD_NOT_RUN;
    if (status == PSA_SUCCESS)
    {
        result = SOLIDSYSLOG_SECURITY_POLICY_OPEN_OPENED;
        self->FaultReported = false;
    }
    else if (status == PSA_ERROR_INVALID_SIGNATURE)
    {
        result = SOLIDSYSLOG_SECURITY_POLICY_OPEN_REJECTED;
        self->FaultReported = false;
    }
    else
    {
        ZephyrHmacSha256Policy_ReportFault(self, SOLIDSYSLOG_CAT_SECURITY_POLICY_OPEN_FAILED, status);
    }
    return result;
}
