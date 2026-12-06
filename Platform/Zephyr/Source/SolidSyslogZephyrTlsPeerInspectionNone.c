/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrTlsPeerInspection.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION)

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/net/tls_credentials.h>

#include "SolidSyslogTlsStreamErrors.h"

bool SolidSyslogZephyrTlsPeerInspection_IsAvailable(void)
{
    return false;
}

/* Nothing here could verify a peer in Zephyr's place, so Zephyr is always
 * asked to, and refuses where it has no anchor. */
bool SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(const sec_tag_t* tags, size_t count)
{
    (void) tags;
    (void) count;
    return true;
}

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
