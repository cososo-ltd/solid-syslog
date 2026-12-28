/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  UDP transport over a Winsock socket to a destination of either address
 *  family, for a UdpSender on a device that may sit on an IPv4 or an IPv6
 *  network.
 *
 *  Open takes no socket: a sender opens its datagram before it resolves its
 *  destination, so the family the socket must be is not known until the first
 *  SendTo. That SendTo takes the socket in the family of the address it is
 *  given, connect()s it (connected UDP) and turns on path-MTU discovery for
 *  that family (IP_MTU_DISCOVER or IPV6_MTU_DISCOVER, set to IP_PMTUDISC_DO),
 *  so a failure to take the socket is a FAILED send and not a failed Open, and
 *  the next SendTo tries again. The socket keeps its family until Close; the
 *  datagram a sender reopens for a new destination takes a new one.
 *
 *  SendTo reports SENT, OVERSIZE (the datagram exceeds the path MTU,
 *  WSAEMSGSIZE), or FAILED. MaxPayload returns the unknown-path payload until
 *  connected - the IPv4 one, the smaller, while no SendTo has yet said which
 *  family the destination is - then tracks the discovered path MTU of the
 *  socket's family.
 *
 *  It sends to the address SolidSyslogWinsockDualStackResolver writes.
 *
 *  The caller must invoke WSAStartup before use and WSACleanup on shutdown; the
 *  library does not manage the Winsock lifecycle. */
#ifndef SOLIDSYSLOGWINSOCKDUALSTACKDATAGRAM_H
#define SOLIDSYSLOGWINSOCKDUALSTACKDATAGRAM_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogDatagram;

    /** Create takes no config; an exhausted pool falls back to the shared
     *  NullDatagram, whose SendTo reports SENT so undeliverables are dropped
     *  rather than backing up the Store. */
    struct SolidSyslogDatagram* SolidSyslogWinsockDualStackDatagram_Create(void);
    /** Release the pool slot, closing the socket if one is held. */
    void SolidSyslogWinsockDualStackDatagram_Destroy(struct SolidSyslogDatagram * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGWINSOCKDUALSTACKDATAGRAM_H */
