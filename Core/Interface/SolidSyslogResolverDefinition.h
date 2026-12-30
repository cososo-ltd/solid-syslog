/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The Resolver vtable (Resolve) - the host-to-address contract an implementor
 *  fills in (the Resolver extension point). */
#ifndef SOLIDSYSLOGRESOLVERDEFINITION_H
#define SOLIDSYSLOGRESOLVERDEFINITION_H

#include <stdint.h>
#include <stdbool.h>

#include "SolidSyslogTransport.h"
#include "SolidSyslogExternC.h"

struct SolidSyslogAddress;

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Extension point for resolving a destination host to a platform address.
     *  Implementors write @p result (caller-owned SolidSyslogAddress storage,
     *  downcast to the platform's concrete address) only on a true return, and
     *  return false on any failure so the caller's unresolved-host path runs.
     *  Honouring @p transport and @p host is best-effort: a fixed-destination
     *  resolver may ignore either. A lookup that touches the network may block.
     *
     *  @p position says which of the host's addresses is wanted, counting from
     *  zero in the order the lookup gives them and wrapping at the end of the
     *  list, so a host with two addresses gives its first again at position 2.
     *  A caller that could not open the address it was given asks for the
     *  next. A resolver with one address to give ignores it. Keep no position
     *  in the resolver: one resolver may serve several senders. */
    struct SolidSyslogResolver
    {
        bool (*Resolve)(
            struct SolidSyslogResolver* base,
            enum SolidSyslogTransport transport,
            const char* host,
            uint16_t port,
            uint8_t position,
            struct SolidSyslogAddress* result
        );
    };

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGRESOLVERDEFINITION_H */
