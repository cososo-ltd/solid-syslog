/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A destination resolver over Zephyr's zsock_getaddrinfo, filling the
 *  Resolver role.
 *
 *  What the resolver does through its vtable is the substance:
 *
 *  - Resolve first reads the host as an address, in either family, and takes
 *    it as written. A name is then asked for only in a family the device has
 *    a preferred global address in; with one in both, or in neither, the
 *    order is Zephyr's.
 *  - The answer at the position asked for is taken, among those in either
 *    family and in the order Zephyr gives them, whole, so a scope an IPv6
 *    answer carries travels with it.
 *  - Answers that hold neither family, and a stack that serves neither, are
 *    reported. Every other failed lookup answers false with no report, and
 *    leaves the address it was handed as it was.
 *  - A numeric host, IPv4 or IPv6, is resolved with no DNS server. A name
 *    needs CONFIG_DNS_RESOLVER where Zephyr's own resolver does the lookup.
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
