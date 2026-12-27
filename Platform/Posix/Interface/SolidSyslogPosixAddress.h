/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A POSIX destination-address handle holding one socket address, of either
 *  family.
 *
 *  A Resolver writes the resolved endpoint into it; a Datagram or Stream reads
 *  it back to send. SolidSyslogPosixResolver writes an IPv4 address, and
 *  SolidSyslogPosixDualStackResolver one of either family. It is a value slot
 *  the two sides share, not a vtable object. */
#ifndef SOLIDSYSLOGPOSIXADDRESS_H
#define SOLIDSYSLOGPOSIXADDRESS_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogAddress;

    /** Draw one per sender from the pool (SOLIDSYSLOG_ADDRESS_POOL_SIZE); on
     *  exhaustion SolidSyslogPosixAddress_Create returns a shared fallback
     *  instead; raise the pool size so that no sender draws it. */
    struct SolidSyslogAddress* SolidSyslogPosixAddress_Create(void);
    /** Release the pool slot. */
    void SolidSyslogPosixAddress_Destroy(struct SolidSyslogAddress * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGPOSIXADDRESS_H */
