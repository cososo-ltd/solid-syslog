/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A destination resolver over lwIP's getaddrinfo that answers in either
 *  address family, for a device that may sit on an IPv4 or an IPv6 network.
 *
 *  What the resolver does through its vtable is the substance:
 *
 *  - Resolve asks the stack for either family (AF_UNSPEC) and writes the one
 *    address it answers with into the destination SolidSyslogAddress. The
 *    stack looks a name up as IPv4 first, and as IPv6 where that finds
 *    nothing, so a host published in both is reached over IPv4.
 *  - An address given as the host is taken as written, in whichever family it
 *    is. An IPv6 address may carry a zone, as a link-local destination must:
 *    "fe80::1%en0", the zone being the name lwIP gives the interface.
 *  - The port is applied to the resolved address, so the caller's port rather
 *    than a service name decides it.
 *  - A lookup that reaches the network blocks the calling task for as long as
 *    the stack's own DNS timeout allows.
 *
 *  A failed lookup returns false, so the caller's unresolved-host error path
 *  runs. An answer in neither family also returns false and is reported as
 *  ADDRESS_FAMILY_UNSUPPORTED.
 *
 *  The address may be of either family, so the transport beside this resolver
 *  must send to both: SolidSyslogLwipSocketDualStackDatagram for UDP, and
 *  SolidSyslogLwipSocketTcpStream for TCP.
 *
 *  Needs an lwIP built with LWIP_SOCKET, LWIP_DNS and LWIP_IPV6. Asking for
 *  the class without them is a link error. */
#ifndef SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVER_H
#define SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVER_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogResolver;

    /** Draw a resolver from the pool (SOLIDSYSLOG_RESOLVER_POOL_SIZE); an
     *  exhausted pool falls back to the shared NullResolver. */
    struct SolidSyslogResolver* SolidSyslogLwipSocketDualStackResolver_Create(void);
    /** Release the pool slot. */
    void SolidSyslogLwipSocketDualStackResolver_Destroy(struct SolidSyslogResolver * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVER_H */
