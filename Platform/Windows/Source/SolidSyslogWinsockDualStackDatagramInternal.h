/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGWINSOCKDUALSTACKDATAGRAMINTERNAL_H
#define SOLIDSYSLOGWINSOCKDUALSTACKDATAGRAMINTERNAL_H

/* Library-internal test seam. Tests replace these function pointers via
   CppUTest's UT_PTR_SET to inject fakes. They are this class's own, so a build
   that links it takes nothing from the IPv4 datagram to get them. */

#include "SolidSyslogExternC.h"

#include <winsock2.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    typedef SOCKET(WSAAPI * WinsockDualStackDatagramSocketFn)(int, int, int);
    typedef int(WSAAPI * WinsockDualStackDatagramSendToFn)(SOCKET, const char*, int, int, const struct sockaddr*, int);
    typedef int(WSAAPI * WinsockDualStackDatagramConnectFn)(SOCKET, const struct sockaddr*, int);
    typedef int(WSAAPI * WinsockDualStackDatagramSetSockOptFn)(SOCKET, int, int, const char*, int);
    typedef int(WSAAPI * WinsockDualStackDatagramGetSockOptFn)(SOCKET, int, int, char*, int*);
    typedef int(WSAAPI * WinsockDualStackDatagramCloseSocketFn)(SOCKET);

    extern WinsockDualStackDatagramSocketFn WinsockDualStackDatagram_socket;
    extern WinsockDualStackDatagramSendToFn WinsockDualStackDatagram_sendto;
    extern WinsockDualStackDatagramConnectFn WinsockDualStackDatagram_connect;
    extern WinsockDualStackDatagramSetSockOptFn WinsockDualStackDatagram_setsockopt;
    extern WinsockDualStackDatagramGetSockOptFn WinsockDualStackDatagram_getsockopt;
    extern WinsockDualStackDatagramCloseSocketFn WinsockDualStackDatagram_closesocket;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGWINSOCKDUALSTACKDATAGRAMINTERNAL_H */
