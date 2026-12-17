/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A destination resolver over Zephyr's zsock_getaddrinfo, filling the
 *  Resolver role.
 *
 *  What the resolver does through its vtable is the substance:
 *
 *  - Resolve asks for an IPv4 address, for the socket type the transport
 *    sends through, and refuses anything else. An answer in another family,
 *    and a stack that will not serve IPv4, are reported.
 *    Every other failed lookup answers false with no report, and leaves the
 *    address it was handed as it was.
 *  - A numeric host is resolved with no DNS server. A name needs
 *    CONFIG_DNS_RESOLVER where Zephyr's own resolver does the lookup.
 *  - The port is applied to the resolved address, so the caller's port rather
 *    than a service name decides it.
 *  - Zephyr takes the answer from the kernel heap, and Resolve gives it back
 *    before it returns. */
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
