/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrResolverErrors.h"
#include "SolidSyslogZephyrResolverPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrResolverErrorSource = {
    "ZephyrResolver",
    SolidSyslogResolverErrors_Name
};

struct SolidSyslogAddress;

enum
{
    ZEPHYR_GETADDRINFO_SUCCESS = 0
};

static bool ZephyrResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
);

static inline int ZephyrResolver_MapTransport(enum SolidSyslogTransport transport);
static inline bool ZephyrResolver_IsFamilyRefusal(int lookup);
static bool ZephyrResolver_StorePreferred(
    const struct zsock_addrinfo* answers,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static const struct zsock_addrinfo* ZephyrResolver_FirstOfFamily(const struct zsock_addrinfo* answers, int family);
static inline void ZephyrResolver_StoreIpv4(
    const struct zsock_addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static inline void ZephyrResolver_StoreIpv6(
    const struct zsock_addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);

void SolidSyslogZephyrResolver_Initialise(struct SolidSyslogResolver* base)
{
    base->Resolve = ZephyrResolver_Resolve;
}

void SolidSyslogZephyrResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

static bool ZephyrResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    (void) base;
    /* Both families in one lookup: Zephyr asks only for those the build has. */
    struct zsock_addrinfo hints = {0};
    hints.ai_family = NET_AF_UNSPEC;
    hints.ai_socktype = ZephyrResolver_MapTransport(transport);
    struct zsock_addrinfo* answers = NULL;
    bool resolved = false;
    int lookup = zsock_getaddrinfo(host, NULL, &hints, &answers);
    if (lookup == ZEPHYR_GETADDRINFO_SUCCESS)
    {
        resolved = ZephyrResolver_StorePreferred(answers, port, result);
        /* Freed whether or not an answer was stored: it is the kernel heap's. */
        zsock_freeaddrinfo(answers);
    }
    else if (ZephyrResolver_IsFamilyRefusal(lookup) == true)
    {
        ZephyrResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }
    else
    {
        /* Any other failure is the name not resolving, which is not
         * reported here. */
    }
    return resolved;
}

static inline int ZephyrResolver_MapTransport(enum SolidSyslogTransport transport)
{
    int socktype = NET_SOCK_DGRAM;
    if (transport == SOLIDSYSLOG_TRANSPORT_TCP)
    {
        socktype = NET_SOCK_STREAM;
    }
    return socktype;
}

/* Zephyr's socket layer and its DNS resolver each have a code for a family
 * they will not serve. */
static inline bool ZephyrResolver_IsFamilyRefusal(int lookup)
{
    return (lookup == DNS_EAI_ADDRFAMILY) || (lookup == DNS_EAI_FAMILY);
}

/* IPv4 where the lookup offers it, wherever in the list it sits, so a
 * destination reached over IPv4 before goes on being reached that way; IPv6
 * where it offers nothing else. */
static bool ZephyrResolver_StorePreferred(
    const struct zsock_addrinfo* answers,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    const struct zsock_addrinfo* ipv4 = ZephyrResolver_FirstOfFamily(answers, NET_AF_INET);
    const struct zsock_addrinfo* ipv6 = ZephyrResolver_FirstOfFamily(answers, NET_AF_INET6);
    bool stored = true;
    if (ipv4 != NULL)
    {
        ZephyrResolver_StoreIpv4(ipv4, port, result);
    }
    else if (ipv6 != NULL)
    {
        ZephyrResolver_StoreIpv6(ipv6, port, result);
    }
    else
    {
        stored = false;
        ZephyrResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }
    return stored;
}

static const struct zsock_addrinfo* ZephyrResolver_FirstOfFamily(const struct zsock_addrinfo* answers, int family)
{
    const struct zsock_addrinfo* found = NULL;
    for (const struct zsock_addrinfo* answer = answers; (answer != NULL) && (found == NULL); answer = answer->ai_next)
    {
        if (answer->ai_family == family)
        {
            found = answer;
        }
    }
    return found;
}

static inline void ZephyrResolver_StoreIpv4(
    const struct zsock_addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct net_sockaddr_in sin = *net_sin(answer->ai_addr);
    sin.sin_port = net_htons(port);
    SolidSyslogZephyrAddress_SetSockaddrIn(result, &sin);
}

/* The whole socket address, so a scope the answer carries travels with it. */
static inline void ZephyrResolver_StoreIpv6(
    const struct zsock_addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct net_sockaddr_in6* sin6 = SolidSyslogZephyrAddress_AsSockaddrIn6(result);
    *sin6 = *net_sin6(answer->ai_addr);
    sin6->sin6_port = net_htons(port);
}
