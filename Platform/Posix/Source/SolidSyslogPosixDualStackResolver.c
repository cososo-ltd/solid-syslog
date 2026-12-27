/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixDualStackResolver.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/socket.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPosixAddressPrivate.h"
#include "SolidSyslogPosixDualStackResolverErrors.h"
#include "SolidSyslogPosixDualStackResolverPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"

const struct SolidSyslogErrorSource SolidSyslogPosixDualStackResolverErrorSource = {
    "PosixDualStackResolver",
    SolidSyslogResolverErrors_Name
};

struct SolidSyslogAddress;

enum
{
    GETADDRINFO_SUCCESS = 0
};

static bool PosixDualStackResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static bool PosixDualStackResolver_LookUp(
    enum SolidSyslogTransport transport,
    const char* host,
    struct addrinfo** answers
);
static bool PosixDualStackResolver_GetAddrInfo(
    enum SolidSyslogTransport transport,
    const char* host,
    int flags,
    struct addrinfo** answers
);
static int PosixDualStackResolver_MapTransport(enum SolidSyslogTransport transport);
static bool PosixDualStackResolver_StorePreferred(
    const struct addrinfo* answers,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static const struct addrinfo* PosixDualStackResolver_FirstOfFamily(const struct addrinfo* answers, int family);
static inline void PosixDualStackResolver_StoreIpv4(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static inline void PosixDualStackResolver_StoreIpv6(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);

void SolidSyslogPosixDualStackResolver_Initialise(struct SolidSyslogResolver* base)
{
    base->Resolve = PosixDualStackResolver_Resolve;
}

void SolidSyslogPosixDualStackResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

static bool PosixDualStackResolver_Resolve(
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

    if (PosixDualStackResolver_LookUp(transport, host, &answers))
    {
        resolved = PosixDualStackResolver_StorePreferred(answers, port, result);
        freeaddrinfo(answers);
    }

    return resolved;
}

/* A literal is taken as written. A name is looked up only in the families the
 * device has an address in, so a device with no IPv4 address is not handed an
 * IPv4 answer it could never send to. That filter is kept from a literal
 * because it counts no loopback address: it would refuse 127.0.0.1 on a device
 * whose other addresses are all IPv6, and ::1 on one whose are all IPv4. */
static bool PosixDualStackResolver_LookUp(
    enum SolidSyslogTransport transport,
    const char* host,
    struct addrinfo** answers
)
{
    bool found = PosixDualStackResolver_GetAddrInfo(transport, host, AI_NUMERICHOST, answers);

    if (!found)
    {
        found = PosixDualStackResolver_GetAddrInfo(transport, host, AI_ADDRCONFIG, answers);
    }

    return found;
}

/* Both families in one lookup. */
static bool PosixDualStackResolver_GetAddrInfo(
    enum SolidSyslogTransport transport,
    const char* host,
    int flags,
    struct addrinfo** answers
)
{
    struct addrinfo hints = {0};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = PosixDualStackResolver_MapTransport(transport);
    hints.ai_flags = flags;

    return getaddrinfo(host, NULL, &hints, answers) == GETADDRINFO_SUCCESS;
}

static int PosixDualStackResolver_MapTransport(enum SolidSyslogTransport transport)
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
static bool PosixDualStackResolver_StorePreferred(
    const struct addrinfo* answers,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    const struct addrinfo* ipv4 = PosixDualStackResolver_FirstOfFamily(answers, AF_INET);
    const struct addrinfo* ipv6 = PosixDualStackResolver_FirstOfFamily(answers, AF_INET6);
    bool stored = true;

    if (ipv4 != NULL)
    {
        PosixDualStackResolver_StoreIpv4(ipv4, port, result);
    }
    else if (ipv6 != NULL)
    {
        PosixDualStackResolver_StoreIpv6(ipv6, port, result);
    }
    else
    {
        stored = false;
        PosixDualStackResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }

    return stored;
}

static const struct addrinfo* PosixDualStackResolver_FirstOfFamily(const struct addrinfo* answers, int family)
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

static inline void PosixDualStackResolver_StoreIpv4(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct sockaddr_in* sin = SolidSyslogPosixAddress_AsSockaddrIn(result);
    *sin = *(const struct sockaddr_in*) answer->ai_addr;
    sin->sin_port = htons(port);
}

/* The whole sockaddr, so the scope a zoned literal named travels with it. */
static inline void PosixDualStackResolver_StoreIpv6(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct sockaddr_in6* sin6 = SolidSyslogPosixAddress_AsSockaddrIn6(result);
    *sin6 = *(const struct sockaddr_in6*) answer->ai_addr;
    sin6->sin6_port = htons(port);
}
