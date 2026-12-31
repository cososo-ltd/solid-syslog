/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogNullResolver.h"

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogTransport.h"

struct SolidSyslogAddress;

static bool NullResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
);

struct SolidSyslogResolver* SolidSyslogNullResolver_Get(void)
{
    static struct SolidSyslogResolver instance = {.Resolve = NullResolver_Resolve};
    return &instance;
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: port and choice are positional, distinct semantics
/* Resolve returns false ("could not resolve") so callers' existing
 * unresolved-host error path runs naturally. In the pool-exhausted
 * fallback case the matching Sender is already on NullSender, so the
 * send chain is broken end-to-end. */
static bool NullResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
)
{
    (void) base;
    (void) transport;
    (void) host;
    (void) port;
    (void) result;
    (void) choice;
    return false;
}

// NOLINTEND(bugprone-easily-swappable-parameters)
