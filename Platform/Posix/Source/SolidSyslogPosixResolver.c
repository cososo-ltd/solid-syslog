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
#include <string.h>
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
static const struct addrinfo* PosixResolver_Chosen(
    const struct addrinfo* answers,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven
);
static const struct addrinfo* PosixResolver_FirstHeld(const struct addrinfo* answers);
static inline bool PosixResolver_IsHeldFamily(int family);
static const struct addrinfo* PosixResolver_AnswerLastGiven(
    const struct addrinfo* answers,
    const struct SolidSyslogAddress* lastGiven
);
static bool PosixResolver_IsAddress(const struct addrinfo* answer, const struct SolidSyslogAddress* address);
static inline bool PosixResolver_IsIpv4Address(const struct addrinfo* answer, const struct SolidSyslogAddress* address);
static inline bool PosixResolver_IsIpv6Address(const struct addrinfo* answer, const struct SolidSyslogAddress* address);
static const struct addrinfo* PosixResolver_AnswerAfter(
    const struct addrinfo* answers,
    const struct addrinfo* answer,
    const struct SolidSyslogAddress* lastGiven
);
static const struct addrinfo* PosixResolver_FirstOther(
    const struct addrinfo* answers,
    const struct SolidSyslogAddress* address
);
static bool PosixResolver_Store(const struct addrinfo* answer, uint16_t port, struct SolidSyslogAddress* result);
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

    struct addrinfo* answers = NULL;
    bool resolved = false;

    if (PosixResolver_LookUp(transport, host, &answers))
    {
        resolved = PosixResolver_Store(PosixResolver_Chosen(answers, choice, result), port, result);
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

/* The answer a choice asks for, among those the address can hold and in the
 * order the system gives them. None where the lookup gave no such answer. */
static const struct addrinfo* PosixResolver_Chosen(
    const struct addrinfo* answers,
    enum SolidSyslogAddressChoice choice,
    const struct SolidSyslogAddress* lastGiven
)
{
    const struct addrinfo* chosen = PosixResolver_FirstHeld(answers);
    const struct addrinfo* same = NULL;

    if (choice != SOLIDSYSLOG_ADDRESS_CHOICE_FIRST)
    {
        same = PosixResolver_AnswerLastGiven(answers, lastGiven);
    }

    if (same == NULL)
    {
        /* The first: it was asked for, or the host no longer has the address
         * last given. */
    }
    else if (choice == SOLIDSYSLOG_ADDRESS_CHOICE_NEXT)
    {
        chosen = PosixResolver_AnswerAfter(answers, same, lastGiven);
    }
    else
    {
        chosen = same;
    }

    return chosen;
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

static const struct addrinfo* PosixResolver_AnswerLastGiven(
    const struct addrinfo* answers,
    const struct SolidSyslogAddress* lastGiven
)
{
    const struct addrinfo* found = NULL;

    for (const struct addrinfo* answer = PosixResolver_FirstHeld(answers); (answer != NULL) && (found == NULL);
         answer = PosixResolver_FirstHeld(answer->ai_next))
    {
        if (PosixResolver_IsAddress(answer, lastGiven))
        {
            found = answer;
        }
    }

    return found;
}

/* The port aside: it is the caller's, and the same in every answer. */
static bool PosixResolver_IsAddress(const struct addrinfo* answer, const struct SolidSyslogAddress* address)
{
    bool same = (answer->ai_family == (int) SolidSyslogPosixAddress_AsConstSockaddr(address)->sa_family);

    if (!same)
    {
        /* Another family, or one the address cannot hold. */
    }
    else if (answer->ai_family == AF_INET)
    {
        same = PosixResolver_IsIpv4Address(answer, address);
    }
    else
    {
        same = PosixResolver_IsIpv6Address(answer, address);
    }

    return same;
}

static inline bool PosixResolver_IsIpv4Address(const struct addrinfo* answer, const struct SolidSyslogAddress* address)
{
    struct sockaddr_in answered;
    struct sockaddr_in given;
    (void) memcpy(&answered, answer->ai_addr, sizeof(answered));
    (void) memcpy(&given, SolidSyslogPosixAddress_AsConstSockaddrIn6(address), sizeof(given));

    return answered.sin_addr.s_addr == given.sin_addr.s_addr;
}

static inline bool PosixResolver_IsIpv6Address(const struct addrinfo* answer, const struct SolidSyslogAddress* address)
{
    struct sockaddr_in6 answered;
    (void) memcpy(&answered, answer->ai_addr, sizeof(answered));
    const struct sockaddr_in6* given = SolidSyslogPosixAddress_AsConstSockaddrIn6(address);

    return (memcmp(&answered.sin6_addr, &given->sin6_addr, sizeof(answered.sin6_addr)) == 0) &&
           (answered.sin6_scope_id == given->sin6_scope_id);
}

/* The first follows the last. An answer that repeats the address last given
 * is passed over, as a hosts file that names it twice would have it, and a
 * host with no other address gives that one. */
static const struct addrinfo* PosixResolver_AnswerAfter(
    const struct addrinfo* answers,
    const struct addrinfo* answer,
    const struct SolidSyslogAddress* lastGiven
)
{
    const struct addrinfo* next = PosixResolver_FirstOther(answer->ai_next, lastGiven);

    if (next == NULL)
    {
        next = PosixResolver_FirstOther(answers, lastGiven);
    }

    if (next == NULL)
    {
        next = answer;
    }

    return next;
}

static const struct addrinfo* PosixResolver_FirstOther(
    const struct addrinfo* answers,
    const struct SolidSyslogAddress* address
)
{
    const struct addrinfo* found = NULL;

    for (const struct addrinfo* answer = PosixResolver_FirstHeld(answers); (answer != NULL) && (found == NULL);
         answer = PosixResolver_FirstHeld(answer->ai_next))
    {
        if (!PosixResolver_IsAddress(answer, address))
        {
            found = answer;
        }
    }

    return found;
}

/* An answer the address can hold, or none where the lookup gave no such
 * answer. */
static bool PosixResolver_Store(const struct addrinfo* answer, uint16_t port, struct SolidSyslogAddress* result)
{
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
