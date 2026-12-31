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

#include "SolidSyslogAddressChoice.h"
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
     *  @p choice says which of the host's addresses is wanted. For any but the
     *  first, @p result holds on entry the address this resolver last wrote
     *  there, and what is wanted is that one again, or the one after it in the
     *  order the lookup gives them. The first follows the last, so a host with
     *  one address gives it whatever the choice. Either gives the host's first
     *  address where the host no longer has the one held. A resolver with one
     *  address to give ignores @p choice. Keep nothing in the resolver between
     *  calls: one resolver may serve several senders. */
    struct SolidSyslogResolver
    {
        bool (*Resolve)(
            struct SolidSyslogResolver* base,
            enum SolidSyslogTransport transport,
            const char* host,
            uint16_t port,
            enum SolidSyslogAddressChoice choice,
            struct SolidSyslogAddress* result
        );
    };

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGRESOLVERDEFINITION_H */
