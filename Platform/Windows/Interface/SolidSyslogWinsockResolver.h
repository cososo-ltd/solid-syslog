/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A blocking DNS resolver over Winsock getaddrinfo that answers in either
 *  address family, for a device that may sit on an IPv4 or an IPv6 network.
 *
 *  Resolve looks the endpoint host up in both families (AF_UNSPEC) through
 *  synchronous getaddrinfo and writes one address into the destination
 *  SolidSyslogAddress: the one asked for among those the lookup returned, in
 *  the order it returned them and in whichever family that is. An address
 *  given as the host is taken as written. A name is first looked up in the
 *  families the device has a global address in (AI_ADDRCONFIG); it costs a
 *  second getaddrinfo call, the first having found the host not to be an
 *  address. A name that lookup does not find is looked up once more in both
 *  families, a third call. The requested transport selects the socktype hint.
 *  An IPv6 address may carry a zone, as a link-local destination must:
 *  "fe80::1%12".
 *
 *  A failed lookup returns false, so the caller's unresolved-host error path
 *  runs. An empty host returns false without a lookup, which Winsock would
 *  answer with this machine's own addresses. An answer in neither family also
 *  returns false and is reported as ADDRESS_FAMILY_UNSUPPORTED.
 *
 *  The caller must invoke WSAStartup before use and WSACleanup on shutdown; the
 *  library does not manage the Winsock lifecycle. */
#ifndef SOLIDSYSLOGWINSOCKRESOLVERH
#define SOLIDSYSLOGWINSOCKRESOLVERH

#include "SolidSyslogResolver.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Create takes no config; an exhausted pool falls back to the shared
     *  NullResolver. */
    struct SolidSyslogResolver* SolidSyslogWinsockResolver_Create(void);
    /** Release the pool slot. */
    void SolidSyslogWinsockResolver_Destroy(struct SolidSyslogResolver * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGWINSOCKRESOLVERH */
