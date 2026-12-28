/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A blocking DNS resolver over Winsock getaddrinfo that answers in either
 *  address family, for a device that may sit on an IPv4 or an IPv6 network.
 *
 *  Resolve looks the endpoint host up in both families (AF_UNSPEC) through
 *  synchronous getaddrinfo and writes one address into the destination
 *  SolidSyslogAddress: the first IPv4 address the lookup returned, or the first
 *  IPv6 address where it returned no IPv4 one. An address given as the host is
 *  taken as written. A name is looked up only in the families the device has
 *  a global address in (AI_ADDRCONFIG), so a device with no IPv4 address is
 *  given the IPv6 answer for a host published in both; it costs a second
 *  getaddrinfo call, the first having found the host not to be an address.
 *  The requested transport selects the socktype hint. An IPv6 address may
 *  carry a zone, as a link-local destination must: "fe80::1%12".
 *
 *  A failed lookup returns false, so the caller's unresolved-host error path
 *  runs. An empty host returns false without a lookup, which Winsock would
 *  answer with this machine's own addresses. An answer in neither family also
 *  returns false and is reported as ADDRESS_FAMILY_UNSUPPORTED.
 *
 *  The address may be of either family, so the transport beside this resolver
 *  must send to both: SolidSyslogWinsockDualStackDatagram for UDP, and
 *  SolidSyslogWinsockTcpStream for TCP.
 *
 *  The caller must invoke WSAStartup before use and WSACleanup on shutdown; the
 *  library does not manage the Winsock lifecycle. */
#ifndef SOLIDSYSLOGWINSOCKDUALSTACKRESOLVER_H
#define SOLIDSYSLOGWINSOCKDUALSTACKRESOLVER_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogResolver;

    /** Create takes no config; an exhausted pool falls back to the shared
     *  NullResolver. */
    struct SolidSyslogResolver* SolidSyslogWinsockDualStackResolver_Create(void);
    /** Release the pool slot. */
    void SolidSyslogWinsockDualStackResolver_Destroy(struct SolidSyslogResolver * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGWINSOCKDUALSTACKRESOLVER_H */
