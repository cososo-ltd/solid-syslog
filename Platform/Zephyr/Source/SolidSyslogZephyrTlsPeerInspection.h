/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRTLSPEERINSPECTION_H
#define SOLIDSYSLOGZEPHYRTLSPEERINSPECTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/net/tls_credentials.h>

#include "SolidSyslogExternC.h"
#include "SolidSyslogTlsFingerprint.h"
#include "SolidSyslogTlsStreamErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* What one connection's handshake is asked about its peer, and what it
     * answered. The build has one of two units behind this: one that has
     * Zephyr show it the peer's certificates, and one that asks it nothing. */
    struct SolidSyslogZephyrTlsPeerInspection
    {
        const char* const * Fingerprints; /* One of which the peer's certificate must match, where there are any. */
        size_t FingerprintCount;
        bool ChainWaived; /* No trust anchor: Zephyr is not asked to verify, and the inspection refuses for it. */
        uint32_t Found; /* What Zephyr found against the peer's certificates. */
        bool Passed; /* The peer's own certificate was seen and nothing refused it. */
        enum SolidSyslogTlsAuthorisation PinVerdict; /* How the peer's certificate fared against the fingerprints. */
    };

    /* Whether any of the tags holds a certificate authority's certificate. */
    bool SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(const sec_tag_t* tags, size_t count);

    /* Whether this build can be shown the peer's certificates at all. */
    bool SolidSyslogZephyrTlsPeerInspection_IsAvailable(void);

    /* Has Zephyr report to inspection during the handshake on fd. The
     * inspection must outlive the socket. Zero, or the errno Zephyr refused
     * with. */
    int SolidSyslogZephyrTlsPeerInspection_Watch(int fd, struct SolidSyslogZephyrTlsPeerInspection* inspection);

    /* The detail for a handshake Zephyr abandoned, given what was found. */
    enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsPeerInspection_Detail(
        const struct SolidSyslogZephyrTlsPeerInspection* inspection
    );

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRTLSPEERINSPECTION_H */
