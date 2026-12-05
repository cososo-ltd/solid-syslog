/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Source identities for the ZephyrStream adapter. What it reports of the
 *  connection carries the portable detail codes in SolidSyslogTcpStreamErrors.h,
 *  and what it reports of TLS those in SolidSyslogTlsStreamErrors.h, each
 *  under its own source. */
#ifndef SOLIDSYSLOGZEPHYRSTREAMERRORS_H
#define SOLIDSYSLOGZEPHYRSTREAMERRORS_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogTlsStreamErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Identity for events raised by a ZephyrStream. A handler matches by
     *  address (event->Source == &SolidSyslogZephyrStreamErrorSource), then
     *  reads event->Detail as an enum SolidSyslogTcpStreamErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrStreamErrorSource;

    /** Identity for the TLS events a ZephyrStream raises. A handler matches by
     *  address (event->Source == &SolidSyslogZephyrStreamTlsErrorSource), then
     *  reads event->Detail as an enum SolidSyslogTlsStreamErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrStreamTlsErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRSTREAMERRORS_H */
