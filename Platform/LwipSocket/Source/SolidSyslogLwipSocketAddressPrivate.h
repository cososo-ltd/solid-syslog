/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGLWIPSOCKETADDRESSPRIVATE_H
#define SOLIDSYSLOGLWIPSOCKETADDRESSPRIVATE_H

#include "lwip/sockets.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "SolidSyslogError.h"
#include "SolidSyslogLwipSocketAddressErrors.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogAddress;

/* One slot of the largest sockaddr the stack is built for: an IPv4 destination
 * and no more where it is built for IPv4 alone. The family every sockaddr
 * starts with says which is held, and is zero until a resolver has written. */
struct SolidSyslogLwipSocketAddress
{
#if LWIP_IPV6
    struct sockaddr_in6 Sockaddr;
#else
    struct sockaddr_in Sockaddr;
#endif
};

void SolidSyslogLwipSocketAddress_Initialise(struct SolidSyslogAddress* base);
void SolidSyslogLwipSocketAddress_Cleanup(struct SolidSyslogAddress* base);

/* What connect and sendto take, whichever family is held. */
static inline const struct sockaddr* SolidSyslogLwipSocketAddress_AsConstSockaddr(const struct SolidSyslogAddress* base)
{
    return (const struct sockaddr*) &((const struct SolidSyslogLwipSocketAddress*) base)->Sockaddr;
}

/* The stack declares sockaddr_in6 only where it is built for IPv6, and gives
 * AF_INET6 the value of AF_UNSPEC where it is not, so an address nothing has
 * written would compare equal to it. Everything that names the family is
 * therefore conditional on the stack's own option. */
#if LWIP_IPV6

/* The slot is declared as the larger family's type, and C defines no access to
 * it through an lvalue of the smaller one. An IPv4 destination is therefore
 * built apart and copied in as bytes, which is defined, and leaves the family
 * where every sockaddr keeps it. */
static inline void SolidSyslogLwipSocketAddress_SetIpv4(
    struct SolidSyslogAddress* base,
    const struct sockaddr_in* answer,
    uint16_t port
)
{
    struct sockaddr_in sin = *answer;
    sin.sin_port = lwip_htons(port);
    (void) memcpy(&((struct SolidSyslogLwipSocketAddress*) base)->Sockaddr, &sin, sizeof(sin));
}

/* The whole sockaddr, so the scope a zoned literal named travels with it. */
static inline void SolidSyslogLwipSocketAddress_SetIpv6(
    struct SolidSyslogAddress* base,
    const struct sockaddr_in6* answer,
    uint16_t port
)
{
    struct sockaddr_in6* sin6 = &((struct SolidSyslogLwipSocketAddress*) base)->Sockaddr;
    *sin6 = *answer;
    sin6->sin6_port = lwip_htons(port);
}

static inline bool SolidSyslogLwipSocketAddress_IsIpv6(const struct SolidSyslogAddress* base)
{
    return ((const struct SolidSyslogLwipSocketAddress*) base)->Sockaddr.sin6_family == (sa_family_t) AF_INET6;
}

static inline socklen_t SolidSyslogLwipSocketAddress_Length(const struct SolidSyslogAddress* base)
{
    return SolidSyslogLwipSocketAddress_IsIpv6(base) ? (socklen_t) sizeof(struct sockaddr_in6)
                                                     : (socklen_t) sizeof(struct sockaddr_in);
}

#else

/* The slot is an IPv4 sockaddr, and is written as one. */
static inline void SolidSyslogLwipSocketAddress_SetIpv4(
    struct SolidSyslogAddress* base,
    const struct sockaddr_in* answer,
    uint16_t port
)
{
    struct sockaddr_in* sin = &((struct SolidSyslogLwipSocketAddress*) base)->Sockaddr;
    *sin = *answer;
    sin->sin_port = lwip_htons(port);
}

static inline bool SolidSyslogLwipSocketAddress_IsIpv6(const struct SolidSyslogAddress* base)
{
    (void) base;
    return false;
}

static inline socklen_t SolidSyslogLwipSocketAddress_Length(const struct SolidSyslogAddress* base)
{
    (void) base;
    return (socklen_t) sizeof(struct sockaddr_in);
}

#endif /* LWIP_IPV6 */

/* Anything that is not IPv6 is taken as IPv4, so an address no resolver has
 * written behaves as it did when IPv4 was the only family. */
static inline int SolidSyslogLwipSocketAddress_Family(const struct SolidSyslogAddress* base)
{
    return SolidSyslogLwipSocketAddress_IsIpv6(base) ? AF_INET6 : AF_INET;
}

static inline void LwipSocketAddress_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogAddressErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogLwipSocketAddressErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGLWIPSOCKETADDRESSPRIVATE_H */
