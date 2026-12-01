/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A destination resolver over Zephyr's zsock_getaddrinfo, filling the
 *  Resolver role. */
#ifndef SOLIDSYSLOGZEPHYRRESOLVER_H
#define SOLIDSYSLOGZEPHYRRESOLVER_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogResolver;

    /** Draw a resolver from the pool (SOLIDSYSLOG_RESOLVER_POOL_SIZE); an
     *  exhausted pool falls back to the shared NullResolver. */
    struct SolidSyslogResolver* SolidSyslogZephyrResolver_Create(void);
    /** Release the pool slot. */
    void SolidSyslogZephyrResolver_Destroy(struct SolidSyslogResolver * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRRESOLVER_H */
