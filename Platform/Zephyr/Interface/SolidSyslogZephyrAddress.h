/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A Zephyr destination-address handle, holding an IPv4 or an IPv6 socket
 *  address in storage sized for the larger.
 *
 *  A Resolver writes the resolved endpoint into it, in whichever family the
 *  lookup answered; a Datagram or a Stream reads it back to send. It is a
 *  value slot the two sides share, not a vtable object. */
#ifndef SOLIDSYSLOGZEPHYRADDRESS_H
#define SOLIDSYSLOGZEPHYRADDRESS_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogAddress;

    /** Draw one per sender from the pool (SOLIDSYSLOG_ADDRESS_POOL_SIZE); on
     *  exhaustion SolidSyslogZephyrAddress_Create returns a shared fallback
     *  instead; raise the pool size so that no sender draws it. */
    struct SolidSyslogAddress* SolidSyslogZephyrAddress_Create(void);
    /** Release the pool slot. */
    void SolidSyslogZephyrAddress_Destroy(struct SolidSyslogAddress * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRADDRESS_H */
