/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "lwip/opt.h"

/* This component resolves names through lwIP's getaddrinfo, which the stack
   provides only when built with both the sockets layer and DNS, and stores an
   IPv6 answer, which the stack has a type for only when built for IPv6. */
#if LWIP_SOCKET && LWIP_DNS && LWIP_IPV6

#include "lwip/netdb.h"
#include "lwip/sockets.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogLwipSocketAddressPrivate.h"
#include "SolidSyslogLwipSocketDualStackResolverErrors.h"
#include "SolidSyslogLwipSocketDualStackResolverPrivate.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"

const struct SolidSyslogErrorSource SolidSyslogLwipSocketDualStackResolverErrorSource = {
    "LwipSocketDualStackResolver",
    SolidSyslogResolverErrors_Name
};

struct SolidSyslogAddress;

enum
{
    GETADDRINFO_SUCCESS = 0
};

static bool LwipSocketDualStackResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static bool LwipSocketDualStackResolver_LookUp(const char* host, struct addrinfo** answer);
static bool LwipSocketDualStackResolver_GetAddrInfo(const char* host, int family, int flags, struct addrinfo** answer);
static bool LwipSocketDualStackResolver_Store(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);

void SolidSyslogLwipSocketDualStackResolver_Initialise(struct SolidSyslogResolver* base)
{
    base->Resolve = LwipSocketDualStackResolver_Resolve;
}

void SolidSyslogLwipSocketDualStackResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

static bool LwipSocketDualStackResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    (void) base;
    /* lwIP's getaddrinfo does not act on ai_socktype, so the transport tells the
     * lookup nothing. The port is applied to the answer instead of being asked
     * for as a service name. */
    (void) transport;

    struct addrinfo* answer = NULL;
    bool resolved = false;

    /* A failed lookup may answer later, and is left to the sender's delivery
     * reporting. */
    if (LwipSocketDualStackResolver_LookUp(host, &answer))
    {
        resolved = LwipSocketDualStackResolver_Store(answer, port, result);
        /* Freed on both paths: the answer comes out of a fixed pool, so a
         * refusal that keeps it spends the pool on destinations we reject. */
        lwip_freeaddrinfo(answer);
    }

    return resolved;
}

/* An address is taken as written. A name gets the one answer the stack gives. */
static bool LwipSocketDualStackResolver_LookUp(const char* host, struct addrinfo** answer)
{
    bool found = LwipSocketDualStackResolver_GetAddrInfo(host, AF_UNSPEC, AI_NUMERICHOST, answer);

    if (!found)
    {
        found = LwipSocketDualStackResolver_GetAddrInfo(host, AF_UNSPEC, 0, answer);
    }

    return found;
}

static bool LwipSocketDualStackResolver_GetAddrInfo(const char* host, int family, int flags, struct addrinfo** answer)
{
    struct addrinfo hints = {0};
    hints.ai_family = family;
    hints.ai_flags = flags;

    return lwip_getaddrinfo(host, NULL, &hints, answer) == GETADDRINFO_SUCCESS;
}

static bool LwipSocketDualStackResolver_Store(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    bool stored = true;

    if (answer->ai_family == AF_INET)
    {
        SolidSyslogLwipSocketAddress_SetIpv4(result, (const struct sockaddr_in*) answer->ai_addr, port);
    }
    else if (answer->ai_family == AF_INET6)
    {
        SolidSyslogLwipSocketAddress_SetIpv6(result, (const struct sockaddr_in6*) answer->ai_addr, port);
    }
    else
    {
        stored = false;
        LwipSocketDualStackResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }

    return stored;
}

#else

/* ISO C forbids an empty translation unit. */
typedef int LwipSocketDualStackResolver_EmptyTranslationUnit;

#endif /* LWIP_SOCKET && LWIP_DNS && LWIP_IPV6 */
