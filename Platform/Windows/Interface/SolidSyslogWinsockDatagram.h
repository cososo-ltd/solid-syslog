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
 *  WSAEMSGSIZE), or FAILED. MaxPayload returns zero until connected, so a
 *  send that fails before then is not read as oversize. It then tracks the
 *  discovered path MTU of the socket's family, and returns the unknown-path
 *  payload for that family where Winsock reports none.
 *
 *  The caller must invoke WSAStartup before use and WSACleanup on shutdown; the
 *  library does not manage the Winsock lifecycle. */
#ifndef SOLIDSYSLOGWINSOCKDATAGRAM_H
#define SOLIDSYSLOGWINSOCKDATAGRAM_H

#include "SolidSyslogDatagram.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Create takes no config; an exhausted pool falls back to the shared
     *  NullDatagram, whose SendTo reports SENT so undeliverables are dropped
     *  rather than backing up the Store. */
    struct SolidSyslogDatagram* SolidSyslogWinsockDatagram_Create(void);
    /** Release the pool slot, closing the socket if one is held. */
    void SolidSyslogWinsockDatagram_Destroy(struct SolidSyslogDatagram * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGWINSOCKDATAGRAM_H */
