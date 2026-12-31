/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogWinsockResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogWinsockAddressPrivate.h"
#include "SolidSyslogWinsockResolverErrors.h"
#include "SolidSyslogWinsockResolverInternal.h"
#include "SolidSyslogWinsockResolverPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogWinsockResolverErrorSource = {
    "WinsockResolver",
    SolidSyslogResolverErrors_Name
};

/* File-local forwarders. Taking the address of a __declspec(dllimport)
   Winsock function for static initialisation triggers MSVC C4232 (the address
   isn't a compile-time constant); forwarding through a static function whose
   address IS a compile-time constant avoids the warning without a suppression. */
static int WSAAPI WinsockResolver_CallGetAddrInfo(
    const char* node,
    const char* service,
    const struct addrinfo* hints,
    struct addrinfo** res
);
static void WSAAPI WinsockResolver_CallFreeAddrInfo(struct addrinfo* res);

WinsockGetAddrInfoFn Winsock_getaddrinfo = WinsockResolver_CallGetAddrInfo;
WinsockFreeAddrInfoFn Winsock_freeaddrinfo = WinsockResolver_CallFreeAddrInfo;

static int WSAAPI WinsockResolver_CallGetAddrInfo(
    const char* node,
    const char* service,
    const struct addrinfo* hints,
    struct addrinfo** res
)
{
    return getaddrinfo(node, service, hints, res);
}

static void WSAAPI WinsockResolver_CallFreeAddrInfo(struct addrinfo* res)
{
    freeaddrinfo(res);
}

enum
{
    GETADDRINFO_SUCCESS = 0,
    GETADDRINFO_NO_FLAGS = 0
};

static bool WinsockResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
);
static inline bool WinsockResolver_NamesAHost(const char* host);
static bool WinsockResolver_LookUp(enum SolidSyslogTransport transport, const char* host, struct addrinfo** answers);
static bool WinsockResolver_GetAddrInfo(
    enum SolidSyslogTransport transport,
    const char* host,
    int flags,
    struct addrinfo** answers
);
static int WinsockResolver_MapTransport(enum SolidSyslogTransport transport);
static bool WinsockResolver_StoreFirst(
    const struct addrinfo* answers,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static const struct addrinfo* WinsockResolver_FirstHeld(const struct addrinfo* answers);
static inline bool WinsockResolver_IsHeldFamily(int family);
static inline void WinsockResolver_StoreIpv4(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static inline void WinsockResolver_StoreIpv6(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);

void SolidSyslogWinsockResolver_Initialise(struct SolidSyslogResolver* base)
{
    base->Resolve = WinsockResolver_Resolve;
}

void SolidSyslogWinsockResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: port and choice are positional, distinct semantics
static bool WinsockResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
)
{
    (void) base;
    (void) choice;

    struct addrinfo* answers = NULL;
    bool resolved = false;

    if (WinsockResolver_NamesAHost(host) && WinsockResolver_LookUp(transport, host, &answers))
    {
        resolved = WinsockResolver_StoreFirst(answers, port, result);
        Winsock_freeaddrinfo(answers);
    }

    return resolved;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

/* Winsock answers an empty name with this machine's own addresses, which
 * would send the records of a device that has no collector yet to itself. */
static inline bool WinsockResolver_NamesAHost(const char* host)
{
    return host[0] != '\0';
}

/* A literal is taken as written, by a lookup that is asked for nothing else.
 * A name is looked up only in the families the device has a global address
 * in, so a device with no IPv4 address is not handed an IPv4 answer it could
 * never send to. A literal is kept from that filter because a loopback address
 * does not count towards it, and a destination given by address is the
 * integrator's choice, not the lookup's. For the same reason the filter
 * refuses every name on a device with no global address at all, so a name it
 * refuses is looked up once more without it: a collector on the device itself
 * is still found by name while the device is off the network. */
static bool WinsockResolver_LookUp(enum SolidSyslogTransport transport, const char* host, struct addrinfo** answers)
{
    bool found = WinsockResolver_GetAddrInfo(transport, host, AI_NUMERICHOST, answers);

    if (!found)
    {
        found = WinsockResolver_GetAddrInfo(transport, host, AI_ADDRCONFIG, answers);
    }
    if (!found)
    {
        found = WinsockResolver_GetAddrInfo(transport, host, GETADDRINFO_NO_FLAGS, answers);
    }

    return found;
}

/* Both families in one lookup. */
static bool WinsockResolver_GetAddrInfo(
    enum SolidSyslogTransport transport,
    const char* host,
    int flags,
    struct addrinfo** answers
)
{
    struct addrinfo hints = {0};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = WinsockResolver_MapTransport(transport);
    hints.ai_flags = flags;

    return Winsock_getaddrinfo(host, NULL, &hints, answers) == GETADDRINFO_SUCCESS;
}

static int WinsockResolver_MapTransport(enum SolidSyslogTransport transport)
{
    int socktype = SOCK_DGRAM;

    if (transport == SOLIDSYSLOG_TRANSPORT_TCP)
    {
        socktype = SOCK_STREAM;
    }

    return socktype;
}

/* The first answer the address can hold, in the order the system gives. */
static bool WinsockResolver_StoreFirst(const struct addrinfo* answers, uint16_t port, struct SolidSyslogAddress* result)
{
    const struct addrinfo* answer = WinsockResolver_FirstHeld(answers);
    bool stored = (answer != NULL);

    if (!stored)
    {
        WinsockResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }
    else if (answer->ai_family == AF_INET)
    {
        WinsockResolver_StoreIpv4(answer, port, result);
    }
    else
    {
        WinsockResolver_StoreIpv6(answer, port, result);
    }

    return stored;
}

static const struct addrinfo* WinsockResolver_FirstHeld(const struct addrinfo* answers)
{
    const struct addrinfo* found = NULL;

    for (const struct addrinfo* answer = answers; (answer != NULL) && (found == NULL); answer = answer->ai_next)
    {
        if (WinsockResolver_IsHeldFamily(answer->ai_family))
        {
            found = answer;
        }
    }

    return found;
}

static inline bool WinsockResolver_IsHeldFamily(int family)
{
    return (family == AF_INET) || (family == AF_INET6);
}

static inline void WinsockResolver_StoreIpv4(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct sockaddr_in sin = *(const struct sockaddr_in*) answer->ai_addr;
    sin.sin_port = htons(port);
    SolidSyslogWinsockAddress_SetSockaddrIn(result, &sin);
}

/* The whole sockaddr, so the scope a zoned literal named travels with it. */
static inline void WinsockResolver_StoreIpv6(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct sockaddr_in6* sin6 = SolidSyslogWinsockAddress_AsSockaddrIn6(result);
    *sin6 = *(const struct sockaddr_in6*) answer->ai_addr;
    sin6->sin6_port = htons(port);
}
