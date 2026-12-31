/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogLwipRawAddressPrivate.h"
#include "SolidSyslogLwipRawMarshalPrivate.h"
#include "SolidSyslogLwipRawResolverErrors.h"
#include "SolidSyslogLwipRawResolverPrivate.h"
#include "SolidSyslogLwipRawZonePrivate.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogTransport.h"
#include "lwip/ip_addr.h"

const struct SolidSyslogErrorSource SolidSyslogLwipRawResolverErrorSource = {
    "LwipRawResolver",
    SolidSyslogResolverErrors_Name
};

struct SolidSyslogAddress;

/* What one parse carries across the marshal hop, and brings back. */
struct LwipRawResolverCall
{
    const char* Host;
    ip_addr_t Parsed;
    bool IsAddress;
};

static bool LwipRawResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
);
static void LwipRawResolver_DoParse(void* context);
static inline struct LwipRawResolverCall* LwipRawResolverCallFromContext(void* context);

void SolidSyslogLwipRawResolver_Initialise(struct SolidSyslogResolver* base)
{
    base->Resolve = LwipRawResolver_Resolve;
}

void SolidSyslogLwipRawResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy resolves cleanly to a failed-lookup error path
     * rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: port and choice are positional, distinct semantics
static bool LwipRawResolver_Resolve(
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
    (void) choice;
    struct SolidSyslogLwipRawAddress* self = SolidSyslogLwipRawAddress_As(result);
    struct LwipRawResolverCall call = {.Host = host, .IsAddress = false};
    SolidSyslogLwipRaw_Marshal(LwipRawResolver_DoParse, &call);
    if (call.IsAddress)
    {
        self->Ip = call.Parsed;
        self->Port = port;
    }
    return call.IsAddress;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

/* Parsing is not always the pure string work it looks. An IPv6 literal that
 * names its zone, "fe80::1%en0", has lwIP look the interface up by name, and
 * the interface list is core state. */
static void LwipRawResolver_DoParse(void* context)
{
    struct LwipRawResolverCall* call = LwipRawResolverCallFromContext(context);
    call->IsAddress = LwipRawZone_IsKnown(call->Host) && (ipaddr_aton(call->Host, &call->Parsed) != 0);
}

/* Recovers the call from the void* context the marshal hands back: the one
 * place this class makes that cast (see D.002). */
static inline struct LwipRawResolverCall* LwipRawResolverCallFromContext(void* context)
{
    return (struct LwipRawResolverCall*) context;
}
