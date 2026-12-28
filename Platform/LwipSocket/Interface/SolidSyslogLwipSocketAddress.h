/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  An lwIP Sockets destination-address handle holding one socket address, of
 *  either family where the stack has both.
 *
 *  A Resolver writes the resolved endpoint into it; a Datagram or Stream reads
 *  it back to send. SolidSyslogLwipSocketResolver writes an IPv4 address, and
 *  SolidSyslogLwipSocketDualStackResolver one of either family. It is a value
 *  slot the two sides share, not a vtable object. The slot is the stack's
 *  sockaddr_storage, which is no larger than an IPv4 address on a stack built
 *  without IPv6.
 *
 *  Needs an lwIP built with LWIP_SOCKET. Asking for the class without it is a
 *  link error. */
#ifndef SOLIDSYSLOGLWIPSOCKETADDRESS_H
#define SOLIDSYSLOGLWIPSOCKETADDRESS_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogAddress;

    /** Draw one per sender from the pool (SOLIDSYSLOG_ADDRESS_POOL_SIZE); on
     *  exhaustion SolidSyslogLwipSocketAddress_Create returns a shared fallback
     *  instead; raise the pool size so that no sender draws it. */
    struct SolidSyslogAddress* SolidSyslogLwipSocketAddress_Create(void);
    /** Release the pool slot. */
    void SolidSyslogLwipSocketAddress_Destroy(struct SolidSyslogAddress * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGLWIPSOCKETADDRESS_H */
