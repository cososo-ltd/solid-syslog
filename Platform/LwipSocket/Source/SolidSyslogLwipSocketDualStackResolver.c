/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "lwip/opt.h"

/* This component resolves names through lwIP's getaddrinfo, which the stack
   provides only when built with both the sockets layer and DNS, and stores an
   IPv6 answer, which the stack has a type for only when built for IPv6. */
#if LWIP_SOCKET && LWIP_DNS && LWIP_IPV6

#include "lwip/ip4_addr.h"
#include "lwip/ip6_addr.h"
#include "lwip/netdb.h"
#include "lwip/netif.h"
#include "lwip/sockets.h"
#include "lwip/tcpip.h"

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
#include "SolidSyslogAddressChoice.h"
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
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
);
static bool LwipSocketDualStackResolver_LookUp(
    const char* host,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven,
    struct addrinfo** answer
);
static inline bool LwipSocketDualStackResolver_GetAddrInfo(
    const char* host,
    const struct addrinfo* hints,
    struct addrinfo** answer
);
static bool LwipSocketDualStackResolver_LookUpName(
    const char* host,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven,
    struct addrinfo** answer
);
static inline bool LwipSocketDualStackResolver_AskForName(const char* host, int family, struct addrinfo** answer);
static int LwipSocketDualStackResolver_FamilyToAsk(void);
#if LWIP_TCPIP_CORE_LOCKING
static inline bool LwipSocketDualStackResolver_HasIpv4Address(const struct netif* netif);
static bool LwipSocketDualStackResolver_HasIpv6Address(const struct netif* netif);
#endif
static int LwipSocketDualStackResolver_FamilyChosen(
    int ownOrder,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven
);
static inline int LwipSocketDualStackResolver_OtherFamily(int family);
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

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: port and choice are positional, distinct semantics
static bool LwipSocketDualStackResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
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
    if (LwipSocketDualStackResolver_LookUp(host, choice, result, &answer))
    {
        resolved = LwipSocketDualStackResolver_Store(answer, port, result);
        /* Freed on both paths: the answer comes out of a fixed pool, so a
         * refusal that keeps it spends the pool on destinations we reject. */
        lwip_freeaddrinfo(answer);
    }

    return resolved;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

/* An address is taken as written. */
static bool LwipSocketDualStackResolver_LookUp(
    const char* host,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven,
    struct addrinfo** answer
)
{
    struct addrinfo hints = {0};
    hints.ai_family = AF_UNSPEC;
    hints.ai_flags = AI_NUMERICHOST;

    bool found = LwipSocketDualStackResolver_GetAddrInfo(host, &hints, answer);

    if (!found)
    {
        found = LwipSocketDualStackResolver_LookUpName(host, choice, lastGiven, answer);
    }

    return found;
}

static inline bool LwipSocketDualStackResolver_GetAddrInfo(
    const char* host,
    const struct addrinfo* hints,
    struct addrinfo** answer
)
{
    return lwip_getaddrinfo(host, NULL, hints, answer) == GETADDRINFO_SUCCESS;
}

/* A name gets the one answer the stack gives, asked for only in a family the
 * device has an address in. A name with no address in a family it is asked
 * for in alone is asked for once more in the stack's own order, so a host
 * with one address gives it whatever the choice. */
static bool LwipSocketDualStackResolver_LookUpName(
    const char* host,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven,
    struct addrinfo** answer
)
{
    int ownOrder = LwipSocketDualStackResolver_FamilyToAsk();
    int family = LwipSocketDualStackResolver_FamilyChosen(ownOrder, choice, lastGiven);
    bool found = LwipSocketDualStackResolver_AskForName(host, family, answer);

    if (!found && (family != ownOrder))
    {
        found = LwipSocketDualStackResolver_AskForName(host, ownOrder, answer);
    }

    return found;
}

static inline bool LwipSocketDualStackResolver_AskForName(const char* host, int family, struct addrinfo** answer)
{
    struct addrinfo hints = {0};
    hints.ai_family = family;

    return LwipSocketDualStackResolver_GetAddrInfo(host, &hints, answer);
}

#if LWIP_TCPIP_CORE_LOCKING

/* The one family the device has an address in. With an address in both, or in
 * neither, the stack's own order stands. */
static int LwipSocketDualStackResolver_FamilyToAsk(void)
{
    bool hasIpv4 = false;
    bool hasIpv6 = false;
    const struct netif* netif = NULL;

    LOCK_TCPIP_CORE();
    NETIF_FOREACH(netif)
    {
        if (LwipSocketDualStackResolver_HasIpv4Address(netif))
        {
            hasIpv4 = true;
        }
        if (LwipSocketDualStackResolver_HasIpv6Address(netif))
        {
            hasIpv6 = true;
        }
    }
    UNLOCK_TCPIP_CORE();

    int family = AF_UNSPEC;

    if (hasIpv4 != hasIpv6)
    {
        family = hasIpv4 ? AF_INET : AF_INET6;
    }

    return family;
}

static inline bool LwipSocketDualStackResolver_HasIpv4Address(const struct netif* netif)
{
    const ip4_addr_t* address = netif_ip4_addr(netif);

    return !ip4_addr_isany_val(*address) && !ip4_addr_isloopback(address);
}

/* An address that leaves the link: valid, and neither link-local nor loopback. */
static bool LwipSocketDualStackResolver_HasIpv6Address(const struct netif* netif)
{
    bool found = false;

    for (size_t index = 0U; (index < (size_t) LWIP_IPV6_NUM_ADDRESSES) && !found; index++)
    {
        const ip6_addr_t* address = netif_ip6_addr(netif, index);

        found = ip6_addr_isvalid(netif_ip6_addr_state(netif, index)) && !ip6_addr_islinklocal(address) &&
                !ip6_addr_isloopback(address);
    }

    return found;
}

#else

/* The interfaces are not this thread's to read without the core lock, so the
 * stack's own order stands. */
static int LwipSocketDualStackResolver_FamilyToAsk(void)
{
    return AF_UNSPEC;
}

#endif /* LWIP_TCPIP_CORE_LOCKING */

/* The stack answers a name with one address, so one family asked for alone
 * stands for an address: the family of the one last given to have it again,
 * the other family to have the next. */
static int LwipSocketDualStackResolver_FamilyChosen(
    int ownOrder,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven
)
{
    int family = ownOrder;

    if ((ownOrder != AF_UNSPEC) || (choice == SOLIDSYSLOG_ADDRESS_CHOICE_FIRST))
    {
        /* The one family the device can reach, or the stack's own order. */
    }
    else if (choice == SOLIDSYSLOG_ADDRESS_CHOICE_SAME)
    {
        family = SolidSyslogLwipSocketAddress_Family(lastGiven);
    }
    else
    {
        family = LwipSocketDualStackResolver_OtherFamily(SolidSyslogLwipSocketAddress_Family(lastGiven));
    }

    return family;
}

static inline int LwipSocketDualStackResolver_OtherFamily(int family)
{
    return (family == AF_INET) ? AF_INET6 : AF_INET;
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
