/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrAesGcmPolicy.h"

#include <psa/crypto.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "SolidSyslogError.h"
#include "SolidSyslogSecurityPolicyCategories.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAesGcmPolicyErrors.h"
#include "SolidSyslogZephyrAesGcmPolicyPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrAesGcmPolicyErrorSource = {
    "ZephyrAesGcmPolicy",
    SolidSyslogAesGcmPolicyErrors_Name
};

enum
{
    GCM_NONCE_SIZE = 12,
    GCM_TAG_SIZE = ZEPHYR_AES_GCM_POLICY_TAG_SIZE,
    AES_GCM_TRAILER_SIZE = GCM_NONCE_SIZE + GCM_TAG_SIZE
};

static inline struct SolidSyslogZephyrAesGcmPolicy* ZephyrAesGcmPolicy_SelfFromBase(
    struct SolidSyslogSecurityPolicy* base
);
static bool ZephyrAesGcmPolicy_SealRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
);
static void ZephyrAesGcmPolicy_ReportFault(
    struct SolidSyslogZephyrAesGcmPolicy* self,
    uint16_t failureCategory,
    enum SolidSyslogAesGcmPolicyErrors failureCode,
    psa_status_t status
);
static enum SolidSyslogSecurityPolicyOpenResult ZephyrAesGcmPolicy_OpenRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
);
static inline size_t ZephyrAesGcmPolicy_BodyLength(const struct SolidSyslogSecurityRecord* record);
static inline bool ZephyrAesGcmPolicy_BodyFitsScratch(const struct SolidSyslogSecurityRecord* record);
static enum SolidSyslogSecurityPolicyOpenResult ZephyrAesGcmPolicy_Decrypt(
    struct SolidSyslogZephyrAesGcmPolicy* self,
    const struct SolidSyslogSecurityRecord* record
);

void SolidSyslogZephyrAesGcmPolicy_Initialise(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogZephyrAesGcmPolicyConfig* config
)
{
    struct SolidSyslogZephyrAesGcmPolicy* self = ZephyrAesGcmPolicy_SelfFromBase(base);
    self->Base.TrailerSize = AES_GCM_TRAILER_SIZE;
    self->Base.SealRecord = ZephyrAesGcmPolicy_SealRecord;
    self->Base.OpenRecord = ZephyrAesGcmPolicy_OpenRecord;
    self->Config = *config;
    self->FaultReported = false;
}

void SolidSyslogZephyrAesGcmPolicy_Cleanup(struct SolidSyslogSecurityPolicy* base)
{
    (void) base;
}

static inline struct SolidSyslogZephyrAesGcmPolicy* ZephyrAesGcmPolicy_SelfFromBase(
    struct SolidSyslogSecurityPolicy* base
)
{
    /* Base is the first member of the instance struct - see Private.h. */
    return (struct SolidSyslogZephyrAesGcmPolicy*) base;
}

static bool ZephyrAesGcmPolicy_SealRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
)
{
    struct SolidSyslogZephyrAesGcmPolicy* self = ZephyrAesGcmPolicy_SelfFromBase(base);
    uint8_t* body = &record->Content[record->HeaderLength];
    size_t bodyLength = ZephyrAesGcmPolicy_BodyLength(record);
    bool sealed = false;
    psa_status_t status = psa_generate_random(record->Trailer, GCM_NONCE_SIZE);
    if (status == PSA_SUCCESS)
    {
        size_t sealedLength = 0U;
        status = psa_aead_encrypt(
            self->Config.Key,
            PSA_ALG_GCM,
            record->Trailer,
            GCM_NONCE_SIZE,
            record->Content,
            record->HeaderLength,
            body,
            bodyLength,
            self->Scratch,
            sizeof self->Scratch,
            &sealedLength
        );
        if (status == PSA_SUCCESS)
        {
            (void) memcpy(body, self->Scratch, bodyLength);
            (void) memcpy(&record->Trailer[GCM_NONCE_SIZE], &self->Scratch[bodyLength], GCM_TAG_SIZE);
            sealed = true;
            self->FaultReported = false;
        }
        else
        {
            ZephyrAesGcmPolicy_ReportFault(
                self,
                SOLIDSYSLOG_CAT_SECURITY_POLICY_SEAL_FAILED,
                SOLIDSYSLOG_AES_GCM_POLICY_ERROR_ENCRYPT_FAILED,
                status
            );
        }
    }
    else
    {
        ZephyrAesGcmPolicy_ReportFault(
            self,
            SOLIDSYSLOG_CAT_SECURITY_POLICY_SEAL_FAILED,
            SOLIDSYSLOG_AES_GCM_POLICY_ERROR_NONCE_FAILED,
            status
        );
    }
    return sealed;
}

/* The first fault in a run is the one reported. PSA answers
 * PSA_ERROR_INVALID_HANDLE for a key it does not hold. */
static void ZephyrAesGcmPolicy_ReportFault(
    struct SolidSyslogZephyrAesGcmPolicy* self,
    uint16_t failureCategory,
    enum SolidSyslogAesGcmPolicyErrors failureCode,
    psa_status_t status
)
{
    if (!self->FaultReported)
    {
        if (status == PSA_ERROR_INVALID_HANDLE)
        {
            ZephyrAesGcmPolicy_ReportStatus(
                SOLIDSYSLOG_CAT_SECURITY_POLICY_KEY_UNAVAILABLE,
                SOLIDSYSLOG_AES_GCM_POLICY_ERROR_KEY_UNAVAILABLE,
                status
            );
        }
        else
        {
            ZephyrAesGcmPolicy_ReportStatus(failureCategory, failureCode, status);
        }
        self->FaultReported = true;
    }
}

/* A body larger than the scratch is one this policy never sealed. */
static enum SolidSyslogSecurityPolicyOpenResult ZephyrAesGcmPolicy_OpenRecord(
    struct SolidSyslogSecurityPolicy* base,
    const struct SolidSyslogSecurityRecord* record
)
{
    struct SolidSyslogZephyrAesGcmPolicy* self = ZephyrAesGcmPolicy_SelfFromBase(base);
    enum SolidSyslogSecurityPolicyOpenResult result = SOLIDSYSLOG_SECURITY_POLICY_OPEN_REJECTED;
    if (ZephyrAesGcmPolicy_BodyFitsScratch(record))
    {
        result = ZephyrAesGcmPolicy_Decrypt(self, record);
    }
    else
    {
        self->FaultReported = false;
    }
    return result;
}

static inline size_t ZephyrAesGcmPolicy_BodyLength(const struct SolidSyslogSecurityRecord* record)
{
    return (size_t) record->ContentLength - (size_t) record->HeaderLength;
}

static inline bool ZephyrAesGcmPolicy_BodyFitsScratch(const struct SolidSyslogSecurityRecord* record)
{
    return ZephyrAesGcmPolicy_BodyLength(record) <= (size_t) SOLIDSYSLOG_MAX_MESSAGE_SIZE;
}

/* PSA takes the ciphertext and its tag as one buffer, and answers
 * PSA_ERROR_INVALID_SIGNATURE for a record that was altered. */
static enum SolidSyslogSecurityPolicyOpenResult ZephyrAesGcmPolicy_Decrypt(
    struct SolidSyslogZephyrAesGcmPolicy* self,
    const struct SolidSyslogSecurityRecord* record
)
{
    uint8_t* body = &record->Content[record->HeaderLength];
    size_t bodyLength = ZephyrAesGcmPolicy_BodyLength(record);
    size_t openedLength = 0U;
    (void) memcpy(self->Scratch, body, bodyLength);
    (void) memcpy(&self->Scratch[bodyLength], &record->Trailer[GCM_NONCE_SIZE], GCM_TAG_SIZE);
    psa_status_t status = psa_aead_decrypt(
        self->Config.Key,
        PSA_ALG_GCM,
        record->Trailer,
        GCM_NONCE_SIZE,
        record->Content,
        record->HeaderLength,
        self->Scratch,
        bodyLength + (size_t) GCM_TAG_SIZE,
        body,
        bodyLength,
        &openedLength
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
        ZephyrAesGcmPolicy_ReportFault(
            self,
            SOLIDSYSLOG_CAT_SECURITY_POLICY_OPEN_FAILED,
            SOLIDSYSLOG_AES_GCM_POLICY_ERROR_DECRYPT_FAILED,
            status
        );
    }
    return result;
}
