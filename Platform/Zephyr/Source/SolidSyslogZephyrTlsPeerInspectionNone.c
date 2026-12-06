/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrTlsPeerInspection.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION)

#include <stdint.h>

#include "SolidSyslogTlsStreamErrors.h"

int SolidSyslogZephyrTlsPeerInspection_Watch(int fd, struct SolidSyslogZephyrTlsPeerInspection* inspection)
{
    (void) fd;
    inspection->Found = 0U;
    return 0;
}

/* Nothing was asked of Zephyr, so there is nothing to tell refusals apart by. */
enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsPeerInspection_Detail(
    const struct SolidSyslogZephyrTlsPeerInspection* inspection
)
{
    (void) inspection;
    return SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION */
