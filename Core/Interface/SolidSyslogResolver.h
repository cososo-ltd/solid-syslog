/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The resolver role: turn a host/port into a destination address (Resolve) for
 *  a later Datagram or Stream to send to. This call dispatches to the injected
 *  resolver's vtable, so behaviour - DNS lookup, numeric parse, or a pinned
 *  fixed destination, and whether it blocks - is that resolver's. */
#ifndef SOLIDSYSLOGRESOLVER_H
#define SOLIDSYSLOGRESOLVER_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"
#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogTransport.h"

struct SolidSyslogAddress;

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogResolver;

    /** Look @p host up and, on success, write the destination into @p result for
     *  a later Datagram or Stream to read. @p result is caller-owned storage (a
     *  platform SolidSyslogAddress from SolidSyslog{Posix,Winsock,PlusTcp,LwipRaw}
     *  Address_Create); the resolver fills it in only when it returns true. A
     *  DNS-backed resolver may block for the lookup; a numeric-literal resolver
     *  does not. Some resolvers pin a fixed destination and ignore @p host
     *  and/or @p transport.
     *
     *  @p choice says which of the host's addresses is wanted: the first, or,
     *  against the address @p result holds from the last Resolve that returned
     *  true, that one again or the one after it. SolidSyslogAddressChoice.h
     *  gives each. A resolver with one address to give answers with it
     *  whatever the choice.
     *
     *  @retval false Not resolved; @p result is left untouched and the caller's
     *                unresolved-host path runs (the send is skipped and retried
     *                on a later SolidSyslog_Service). */
    bool SolidSyslogResolver_Resolve(
        struct SolidSyslogResolver * resolver,
        enum SolidSyslogTransport transport,
        const char* host,
        uint16_t port,
        enum SolidSyslogAddressChoice choice,
        struct SolidSyslogAddress* result
    );

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGRESOLVER_H */
