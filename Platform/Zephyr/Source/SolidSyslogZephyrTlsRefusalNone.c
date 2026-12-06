/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrTlsRefusal.h"

#if !defined(CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_REFUSAL_DETAIL)

#include <stdint.h>

#include "SolidSyslogTlsStreamErrors.h"

int SolidSyslogZephyrTlsRefusal_Watch(int fd, uint32_t* verdict)
{
    (void) fd;
    *verdict = 0U;
    return 0;
}

/* Nothing was asked of Zephyr, so there is nothing to tell refusals apart by. */
enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsRefusal_Detail(uint32_t verdict)
{
    (void) verdict;
    return SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_REFUSAL_DETAIL */
