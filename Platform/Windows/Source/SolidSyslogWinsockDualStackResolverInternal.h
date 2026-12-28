/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGWINSOCKDUALSTACKRESOLVERINTERNAL_H
#define SOLIDSYSLOGWINSOCKDUALSTACKRESOLVERINTERNAL_H

/* Library-internal test seam. Tests replace these function pointers via
   CppUTest's UT_PTR_SET to inject fakes. They are this class's own, so a build
   that links it takes nothing from the IPv4 resolver to get them. */

#include "SolidSyslogExternC.h"

#include <winsock2.h>
#include <ws2tcpip.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    typedef int(WSAAPI * WinsockDualStackResolverGetAddrInfoFn)(
        const char*,
        const char*,
        const struct addrinfo*,
        struct addrinfo**
    );
    typedef void(WSAAPI * WinsockDualStackResolverFreeAddrInfoFn)(struct addrinfo*);

    extern WinsockDualStackResolverGetAddrInfoFn WinsockDualStackResolver_getaddrinfo;
    extern WinsockDualStackResolverFreeAddrInfoFn WinsockDualStackResolver_freeaddrinfo;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGWINSOCKDUALSTACKRESOLVERINTERNAL_H */
