/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  UDP transport over a POSIX socket to a destination of either address
 *  family, for a UdpSender on a device that may sit on an IPv4 or an IPv6
 *  network.
 *
 *  Open takes no socket: a sender opens its datagram before it resolves its
 *  destination, so the family the socket must be is not known until the first
 *  SendTo. That SendTo takes the socket in the family of the address it is
 *  given, connect()s it (connected UDP) and turns on path-MTU discovery for
 *  that family (IP_PMTUDISC_DO or IPV6_PMTUDISC_DO), so a failure to take the
 *  socket is a FAILED send and not a failed Open, and the next SendTo tries
 *  again. The socket keeps its family until Close; the datagram a sender
 *  reopens for a new destination takes a new one.
 *
 *  SendTo reports SENT, OVERSIZE (the datagram exceeds the path MTU,
 *  EMSGSIZE), or FAILED. MaxPayload returns zero until connected, so a send
 *  that fails before then is not read as oversize. It then tracks the
 *  discovered path MTU of the socket's family, and returns the unknown-path
 *  payload for that family where the kernel reports none. */
#ifndef SOLIDSYSLOGPOSIXDATAGRAM_H
#define SOLIDSYSLOGPOSIXDATAGRAM_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogDatagram;

    /** Create takes no config; an exhausted pool falls back to the shared
     *  NullDatagram, whose SendTo reports SENT so undeliverables are dropped
     *  rather than backing up the Store. */
    struct SolidSyslogDatagram* SolidSyslogPosixDatagram_Create(void);
    /** Release the pool slot, closing the socket if one is held. */
    void SolidSyslogPosixDatagram_Destroy(struct SolidSyslogDatagram * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGPOSIXDATAGRAM_H */
