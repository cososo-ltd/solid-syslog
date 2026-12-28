/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogWinsockDualStackResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogWinsockAddressPrivate.h"
#include "SolidSyslogWinsockDualStackResolverErrors.h"
#include "SolidSyslogWinsockDualStackResolverInternal.h"
#include "SolidSyslogWinsockDualStackResolverPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogWinsockDualStackResolverErrorSource = {
    "WinsockDualStackResolver",
    SolidSyslogResolverErrors_Name
};

/* File-local forwarders. Taking the address of a __declspec(dllimport)
   Winsock function for static initialisation triggers MSVC C4232 (the address
   isn't a compile-time constant); forwarding through a static function whose
   address IS a compile-time constant avoids the warning without a suppression. */
static int WSAAPI WinsockDualStackResolver_CallGetAddrInfo(
    const char* node,
    const char* service,
    const struct addrinfo* hints,
    struct addrinfo** res
);
static void WSAAPI WinsockDualStackResolver_CallFreeAddrInfo(struct addrinfo* res);

WinsockDualStackResolverGetAddrInfoFn WinsockDualStackResolver_getaddrinfo = WinsockDualStackResolver_CallGetAddrInfo;
WinsockDualStackResolverFreeAddrInfoFn WinsockDualStackResolver_freeaddrinfo =
    WinsockDualStackResolver_CallFreeAddrInfo;

static int WSAAPI WinsockDualStackResolver_CallGetAddrInfo(
    const char* node,
    const char* service,
    const struct addrinfo* hints,
    struct addrinfo** res
)
{
    return getaddrinfo(node, service, hints, res);
}

static void WSAAPI WinsockDualStackResolver_CallFreeAddrInfo(struct addrinfo* res)
{
    freeaddrinfo(res);
}

enum
{
    GETADDRINFO_SUCCESS = 0
};

static bool WinsockDualStackResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static inline bool WinsockDualStackResolver_NamesAHost(const char* host);
static bool WinsockDualStackResolver_LookUp(
    enum SolidSyslogTransport transport,
    const char* host,
    struct addrinfo** answers
);
static bool WinsockDualStackResolver_GetAddrInfo(
    enum SolidSyslogTransport transport,
    const char* host,
    int flags,
    struct addrinfo** answers
);
static int WinsockDualStackResolver_MapTransport(enum SolidSyslogTransport transport);
static bool WinsockDualStackResolver_StorePreferred(
    const struct addrinfo* answers,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static const struct addrinfo* WinsockDualStackResolver_FirstOfFamily(const struct addrinfo* answers, int family);
static inline void WinsockDualStackResolver_StoreIpv4(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static inline void WinsockDualStackResolver_StoreIpv6(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);

void SolidSyslogWinsockDualStackResolver_Initialise(struct SolidSyslogResolver* base)
{
    base->Resolve = WinsockDualStackResolver_Resolve;
}

void SolidSyslogWinsockDualStackResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

static bool WinsockDualStackResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    (void) base;

    struct addrinfo* answers = NULL;
    bool resolved = false;

    if (WinsockDualStackResolver_NamesAHost(host) && WinsockDualStackResolver_LookUp(transport, host, &answers))
    {
        resolved = WinsockDualStackResolver_StorePreferred(answers, port, result);
        WinsockDualStackResolver_freeaddrinfo(answers);
    }

    return resolved;
}

/* Winsock answers an empty name with this machine's own addresses, which
 * would send the records of a device that has no collector yet to itself. */
static inline bool WinsockDualStackResolver_NamesAHost(const char* host)
{
    return host[0] != '\0';
}

/* A literal is taken as written, by a lookup that is asked for nothing else.
 * A name is looked up only in the families the device has a global address
 * in, so a device with no IPv4 address is not handed an IPv4 answer it could
 * never send to. A literal is kept from that filter because a loopback address
 * does not count towards it, and a destination given by address is the
 * integrator's choice, not the lookup's. */
static bool WinsockDualStackResolver_LookUp(
    enum SolidSyslogTransport transport,
    const char* host,
    struct addrinfo** answers
)
{
    bool found = WinsockDualStackResolver_GetAddrInfo(transport, host, AI_NUMERICHOST, answers);

    if (!found)
    {
        found = WinsockDualStackResolver_GetAddrInfo(transport, host, AI_ADDRCONFIG, answers);
    }

    return found;
}

/* Both families in one lookup. */
static bool WinsockDualStackResolver_GetAddrInfo(
    enum SolidSyslogTransport transport,
    const char* host,
    int flags,
    struct addrinfo** answers
)
{
    struct addrinfo hints = {0};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = WinsockDualStackResolver_MapTransport(transport);
    hints.ai_flags = flags;

    return WinsockDualStackResolver_getaddrinfo(host, NULL, &hints, answers) == GETADDRINFO_SUCCESS;
}

static int WinsockDualStackResolver_MapTransport(enum SolidSyslogTransport transport)
{
    int socktype = SOCK_DGRAM;

    if (transport == SOLIDSYSLOG_TRANSPORT_TCP)
    {
        socktype = SOCK_STREAM;
    }

    return socktype;
}

/* IPv4 where the lookup offers it, wherever in the list it sits, so a
 * destination reached over IPv4 before goes on being reached that way; IPv6
 * where it offers nothing else. */
static bool WinsockDualStackResolver_StorePreferred(
    const struct addrinfo* answers,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    const struct addrinfo* ipv4 = WinsockDualStackResolver_FirstOfFamily(answers, AF_INET);
    const struct addrinfo* ipv6 = WinsockDualStackResolver_FirstOfFamily(answers, AF_INET6);
    bool stored = true;

    if (ipv4 != NULL)
    {
        WinsockDualStackResolver_StoreIpv4(ipv4, port, result);
    }
    else if (ipv6 != NULL)
    {
        WinsockDualStackResolver_StoreIpv6(ipv6, port, result);
    }
    else
    {
        stored = false;
        WinsockDualStackResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }

    return stored;
}

static const struct addrinfo* WinsockDualStackResolver_FirstOfFamily(const struct addrinfo* answers, int family)
{
    const struct addrinfo* found = NULL;

    for (const struct addrinfo* answer = answers; (answer != NULL) && (found == NULL); answer = answer->ai_next)
    {
        if (answer->ai_family == family)
        {
            found = answer;
        }
    }

    return found;
}

static inline void WinsockDualStackResolver_StoreIpv4(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct sockaddr_in* sin = SolidSyslogWinsockAddress_AsSockaddrIn(result);
    *sin = *(const struct sockaddr_in*) answer->ai_addr;
    sin->sin_port = htons(port);
}

/* The whole sockaddr, so the scope a zoned literal named travels with it. */
static inline void WinsockDualStackResolver_StoreIpv6(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct sockaddr_in6* sin6 = SolidSyslogWinsockAddress_AsSockaddrIn6(result);
    *sin6 = *(const struct sockaddr_in6*) answer->ai_addr;
    sin6->sin6_port = htons(port);
}
