/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogPosixResolver.h"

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
#include "SolidSyslogPosixResolverErrors.h"
#include "SolidSyslogPosixResolverPrivate.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogTransport.h"

const struct SolidSyslogErrorSource SolidSyslogPosixResolverErrorSource = {
    "PosixResolver",
    SolidSyslogResolverErrors_Name
};

struct SolidSyslogAddress;

enum
{
    GETADDRINFO_SUCCESS = 0
};

static bool PosixResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
);
static bool PosixResolver_LookUp(enum SolidSyslogTransport transport, const char* host, struct addrinfo** answers);
static bool PosixResolver_GetAddrInfo(
    enum SolidSyslogTransport transport,
    const char* host,
    int flags,
    struct addrinfo** answers
);
static int PosixResolver_MapTransport(enum SolidSyslogTransport transport);
static bool PosixResolver_StoreFirst(const struct addrinfo* answers, uint16_t port, struct SolidSyslogAddress* result);
static const struct addrinfo* PosixResolver_FirstHeld(const struct addrinfo* answers);
static inline bool PosixResolver_IsHeldFamily(int family);
static inline void PosixResolver_StoreIpv4(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);
static inline void PosixResolver_StoreIpv6(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
);

void SolidSyslogPosixResolver_Initialise(struct SolidSyslogResolver* base)
{
    base->Resolve = PosixResolver_Resolve;
}

void SolidSyslogPosixResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: port and choice are positional, distinct semantics
static bool PosixResolver_Resolve(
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

    if (PosixResolver_LookUp(transport, host, &answers))
    {
        resolved = PosixResolver_StoreFirst(answers, port, result);
        freeaddrinfo(answers);
    }

    return resolved;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

/* A literal is taken as written. A name is looked up only in the families the
 * device has an address in, so a device with no IPv4 address is not handed an
 * IPv4 answer it could never send to. That filter is kept from a literal
 * because it counts no loopback address: it would refuse 127.0.0.1 on a device
 * whose other addresses are all IPv6, and ::1 on one whose are all IPv4. */
static bool PosixResolver_LookUp(enum SolidSyslogTransport transport, const char* host, struct addrinfo** answers)
{
    bool found = PosixResolver_GetAddrInfo(transport, host, AI_NUMERICHOST, answers);

    if (!found)
    {
        found = PosixResolver_GetAddrInfo(transport, host, AI_ADDRCONFIG, answers);
    }

    return found;
}

/* Both families in one lookup. */
static bool PosixResolver_GetAddrInfo(
    enum SolidSyslogTransport transport,
    const char* host,
    int flags,
    struct addrinfo** answers
)
{
    struct addrinfo hints = {0};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = PosixResolver_MapTransport(transport);
    hints.ai_flags = flags;

    return getaddrinfo(host, NULL, &hints, answers) == GETADDRINFO_SUCCESS;
}

static int PosixResolver_MapTransport(enum SolidSyslogTransport transport)
{
    int socktype = SOCK_DGRAM;

    if (transport == SOLIDSYSLOG_TRANSPORT_TCP)
    {
        socktype = SOCK_STREAM;
    }

    return socktype;
}

/* The first answer the address can hold, in the order the system gives. */
static bool PosixResolver_StoreFirst(const struct addrinfo* answers, uint16_t port, struct SolidSyslogAddress* result)
{
    const struct addrinfo* answer = PosixResolver_FirstHeld(answers);
    bool stored = (answer != NULL);

    if (!stored)
    {
        PosixResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }
    else if (answer->ai_family == AF_INET)
    {
        PosixResolver_StoreIpv4(answer, port, result);
    }
    else
    {
        PosixResolver_StoreIpv6(answer, port, result);
    }

    return stored;
}

static const struct addrinfo* PosixResolver_FirstHeld(const struct addrinfo* answers)
{
    const struct addrinfo* found = NULL;

    for (const struct addrinfo* answer = answers; (answer != NULL) && (found == NULL); answer = answer->ai_next)
    {
        if (PosixResolver_IsHeldFamily(answer->ai_family))
        {
            found = answer;
        }
    }

    return found;
}

static inline bool PosixResolver_IsHeldFamily(int family)
{
    return (family == AF_INET) || (family == AF_INET6);
}

static inline void PosixResolver_StoreIpv4(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct sockaddr_in sin = *(const struct sockaddr_in*) answer->ai_addr;
    sin.sin_port = htons(port);
    SolidSyslogPosixAddress_SetSockaddrIn(result, &sin);
}

/* The whole sockaddr, so the scope a zoned literal named travels with it. */
static inline void PosixResolver_StoreIpv6(
    const struct addrinfo* answer,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    struct sockaddr_in6* sin6 = SolidSyslogPosixAddress_AsSockaddrIn6(result);
    *sin6 = *(const struct sockaddr_in6*) answer->ai_addr;
    sin6->sin6_port = htons(port);
}
