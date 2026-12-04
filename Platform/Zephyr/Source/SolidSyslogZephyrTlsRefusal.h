/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRTLSREFUSAL_H
#define SOLIDSYSLOGZEPHYRTLSREFUSAL_H

#include <stdint.h>

#include "SolidSyslogExternC.h"
#include "SolidSyslogTlsStreamErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Why Zephyr refused a peer. The build has one of two units behind this:
 * one that has Zephyr say what it found against the certificate, and one
 * that asks it nothing. */

    /* Has Zephyr leave what it finds against the peer's certificate in verdict,
 * which must outlive the socket. Zero, or the errno Zephyr refused with. */
    int SolidSyslogZephyrTlsRefusal_Watch(int fd, uint32_t* verdict);

    /* The detail for a handshake Zephyr abandoned, given what was found. */
    enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsRefusal_Detail(uint32_t verdict);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRTLSREFUSAL_H */
