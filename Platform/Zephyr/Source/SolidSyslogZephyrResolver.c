/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/socket.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogAddressChoice.h"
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
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
);

static int ZephyrResolver_LookUp(
    enum SolidSyslogTransport transport,
    const char* host,
    struct zsock_addrinfo** answers
);
static inline int ZephyrResolver_MapTransport(enum SolidSyslogTransport transport);
static int ZephyrResolver_FamilyToAsk(void);
static void ZephyrResolver_NoteIpv4Address(struct net_if* iface, void* context);
static inline bool ZephyrResolver_IsFamilyRefusal(int lookup);
static const struct zsock_addrinfo* ZephyrResolver_Chosen(
    const struct zsock_addrinfo* answers,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven
);
static const struct zsock_addrinfo* ZephyrResolver_FirstHeld(const struct zsock_addrinfo* answers);
static inline bool ZephyrResolver_IsHeldFamily(int family);
static const struct zsock_addrinfo* ZephyrResolver_AnswerLastGiven(
    const struct zsock_addrinfo* answers,
    const struct SolidSyslogAddress* lastGiven
);
static bool ZephyrResolver_IsAddress(const struct zsock_addrinfo* answer, const struct SolidSyslogAddress* address);
static inline bool ZephyrResolver_IsIpv4Address(
    const struct zsock_addrinfo* answer,
    const struct SolidSyslogAddress* address
);
static inline bool ZephyrResolver_IsIpv6Address(
    const struct zsock_addrinfo* answer,
    const struct SolidSyslogAddress* address
);
static const struct zsock_addrinfo* ZephyrResolver_AnswerAfter(
    const struct zsock_addrinfo* answers,
    const struct zsock_addrinfo* answer,
    const struct SolidSyslogAddress* lastGiven
);
static const struct zsock_addrinfo* ZephyrResolver_FirstOther(
    const struct zsock_addrinfo* answers,
    const struct SolidSyslogAddress* address
);
static bool ZephyrResolver_Store(const struct zsock_addrinfo* answer, uint16_t port, struct SolidSyslogAddress* result);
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

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: port and choice are positional, distinct semantics
static bool ZephyrResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
)
{
    (void) base;
    struct zsock_addrinfo* answers = NULL;
    bool resolved = false;
    int lookup = ZephyrResolver_LookUp(transport, host, &answers);
    if (lookup == ZEPHYR_GETADDRINFO_SUCCESS)
    {
        resolved = ZephyrResolver_Store(ZephyrResolver_Chosen(answers, choice, result), port, result);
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

// NOLINTEND(bugprone-easily-swappable-parameters)

/* An address is taken as written. A name is asked for only in a family the
 * device has an address in. */
static int ZephyrResolver_LookUp(enum SolidSyslogTransport transport, const char* host, struct zsock_addrinfo** answers)
{
    struct zsock_addrinfo hints = {0};
    hints.ai_family = NET_AF_UNSPEC;
    hints.ai_socktype = ZephyrResolver_MapTransport(transport);
    hints.ai_flags = ZSOCK_AI_NUMERICHOST;
    int lookup = zsock_getaddrinfo(host, NULL, &hints, answers);
    if (lookup != ZEPHYR_GETADDRINFO_SUCCESS)
    {
        hints.ai_family = ZephyrResolver_FamilyToAsk();
        hints.ai_flags = 0;
        lookup = zsock_getaddrinfo(host, NULL, &hints, answers);
    }
    return lookup;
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

/* The one family the device has a global address in. With one in both, or in
 * neither, the order is Zephyr's. */
static int ZephyrResolver_FamilyToAsk(void)
{
    bool hasIpv4 = false;
    net_if_foreach(ZephyrResolver_NoteIpv4Address, &hasIpv4);
    struct net_if* anyInterface = NULL;
    bool hasIpv6 = (net_if_ipv6_get_global_addr(NET_ADDR_PREFERRED, &anyInterface) != NULL);
    int family = NET_AF_UNSPEC;
    if (hasIpv4 != hasIpv6)
    {
        family = hasIpv4 ? NET_AF_INET : NET_AF_INET6;
    }
    return family;
}

static void ZephyrResolver_NoteIpv4Address(struct net_if* iface, void* context)
{
    bool* hasIpv4 = context;
    if (net_if_ipv4_get_global_addr(iface, NET_ADDR_PREFERRED) != NULL)
    {
        *hasIpv4 = true;
    }
}

/* Zephyr's socket layer and its DNS resolver each have a code for a family
 * they will not serve. */
static inline bool ZephyrResolver_IsFamilyRefusal(int lookup)
{
    return (lookup == DNS_EAI_ADDRFAMILY) || (lookup == DNS_EAI_FAMILY);
}

/* The answer a choice asks for, among those the address can hold and in the
 * order Zephyr gives them. None where the lookup gave no such answer. */
static const struct zsock_addrinfo* ZephyrResolver_Chosen(
    const struct zsock_addrinfo* answers,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven
)
{
    const struct zsock_addrinfo* chosen = ZephyrResolver_FirstHeld(answers);
    const struct zsock_addrinfo* same = NULL;
    if (choice != SOLIDSYSLOG_ADDRESS_CHOICE_FIRST)
    {
        same = ZephyrResolver_AnswerLastGiven(answers, lastGiven);
    }
    if (same == NULL)
    {
        /* The first: it was asked for, or the host no longer has the address
         * last given. */
    }
    else if (choice == SOLIDSYSLOG_ADDRESS_CHOICE_NEXT)
    {
        chosen = ZephyrResolver_AnswerAfter(answers, same, lastGiven);
    }
    else
    {
        chosen = same;
    }
    return chosen;
}

static const struct zsock_addrinfo* ZephyrResolver_FirstHeld(const struct zsock_addrinfo* answers)
{
    const struct zsock_addrinfo* found = NULL;
    for (const struct zsock_addrinfo* answer = answers; (answer != NULL) && (found == NULL); answer = answer->ai_next)
    {
        if (ZephyrResolver_IsHeldFamily(answer->ai_family))
        {
            found = answer;
        }
    }
    return found;
}

static inline bool ZephyrResolver_IsHeldFamily(int family)
{
    return (family == NET_AF_INET) || (family == NET_AF_INET6);
}

static const struct zsock_addrinfo* ZephyrResolver_AnswerLastGiven(
    const struct zsock_addrinfo* answers,
    const struct SolidSyslogAddress* lastGiven
)
{
    const struct zsock_addrinfo* found = NULL;
    for (const struct zsock_addrinfo* answer = ZephyrResolver_FirstHeld(answers); (answer != NULL) && (found == NULL);
         answer = ZephyrResolver_FirstHeld(answer->ai_next))
    {
        if (ZephyrResolver_IsAddress(answer, lastGiven))
        {
            found = answer;
        }
    }
    return found;
}

/* The port aside: it is the caller's, and the same in every answer. */
static bool ZephyrResolver_IsAddress(const struct zsock_addrinfo* answer, const struct SolidSyslogAddress* address)
{
    bool same = (answer->ai_family == (int) SolidSyslogZephyrAddress_AsConstSockaddr(address)->sa_family);
    if (!same)
    {
        /* Another family, or one the address cannot hold. */
    }
    else if (answer->ai_family == NET_AF_INET)
    {
        same = ZephyrResolver_IsIpv4Address(answer, address);
    }
    else
    {
        same = ZephyrResolver_IsIpv6Address(answer, address);
    }
    return same;
}

static inline bool ZephyrResolver_IsIpv4Address(
    const struct zsock_addrinfo* answer,
    const struct SolidSyslogAddress* address
)
{
    struct net_sockaddr_in given;
    (void) memcpy(&given, SolidSyslogZephyrAddress_AsConstSockaddrIn6(address), sizeof(given));
    return net_sin(answer->ai_addr)->sin_addr.s_addr == given.sin_addr.s_addr;
}

static inline bool ZephyrResolver_IsIpv6Address(
    const struct zsock_addrinfo* answer,
    const struct SolidSyslogAddress* address
)
{
    const struct net_sockaddr_in6* answered = net_sin6(answer->ai_addr);
    const struct net_sockaddr_in6* given = SolidSyslogZephyrAddress_AsConstSockaddrIn6(address);
    return (memcmp(&answered->sin6_addr, &given->sin6_addr, sizeof(answered->sin6_addr)) == 0) &&
           (answered->sin6_scope_id == given->sin6_scope_id);
}

/* The first follows the last. An answer that repeats the address last given
 * is passed over, and a host with no other address gives that one. */
static const struct zsock_addrinfo* ZephyrResolver_AnswerAfter(
    const struct zsock_addrinfo* answers,
    const struct zsock_addrinfo* answer,
    const struct SolidSyslogAddress* lastGiven
)
{
    const struct zsock_addrinfo* next = ZephyrResolver_FirstOther(answer->ai_next, lastGiven);
    if (next == NULL)
    {
        next = ZephyrResolver_FirstOther(answers, lastGiven);
    }
    if (next == NULL)
    {
        next = answer;
    }
    return next;
}

static const struct zsock_addrinfo* ZephyrResolver_FirstOther(
    const struct zsock_addrinfo* answers,
    const struct SolidSyslogAddress* address
)
{
    const struct zsock_addrinfo* found = NULL;
    for (const struct zsock_addrinfo* answer = ZephyrResolver_FirstHeld(answers); (answer != NULL) && (found == NULL);
         answer = ZephyrResolver_FirstHeld(answer->ai_next))
    {
        if (!ZephyrResolver_IsAddress(answer, address))
        {
            found = answer;
        }
    }
    return found;
}

/* An answer the address can hold, or none where the lookup gave no such
 * answer. */
static bool ZephyrResolver_Store(const struct zsock_addrinfo* answer, uint16_t port, struct SolidSyslogAddress* result)
{
    bool stored = (answer != NULL);
    if (!stored)
    {
        ZephyrResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }
    else if (answer->ai_family == NET_AF_INET)
    {
        ZephyrResolver_StoreIpv4(answer, port, result);
    }
    else
    {
        ZephyrResolver_StoreIpv6(answer, port, result);
    }
    return stored;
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
