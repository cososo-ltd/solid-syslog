/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGLWIPSOCKETADDRESSPRIVATE_H
#define SOLIDSYSLOGLWIPSOCKETADDRESSPRIVATE_H

#include "lwip/sockets.h"

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogLwipSocketAddressErrors.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogAddress;

/* One slot of the stack's own sockaddr_storage, which is as large as the
 * families the stack is built for: an IPv4 destination and no more where it is
 * built for IPv4 alone. The family every sockaddr starts with says which is
 * held, and is zero until a resolver has written. */
struct SolidSyslogLwipSocketAddress
{
    struct sockaddr_storage Sockaddr;
};

void SolidSyslogLwipSocketAddress_Initialise(struct SolidSyslogAddress* base);
void SolidSyslogLwipSocketAddress_Cleanup(struct SolidSyslogAddress* base);

static inline struct sockaddr_in* SolidSyslogLwipSocketAddress_AsSockaddrIn(struct SolidSyslogAddress* base)
{
    return (struct sockaddr_in*) &((struct SolidSyslogLwipSocketAddress*) base)->Sockaddr;
}

static inline const struct sockaddr_in* SolidSyslogLwipSocketAddress_AsConstSockaddrIn(
    const struct SolidSyslogAddress* base
)
{
    return (const struct sockaddr_in*) &((const struct SolidSyslogLwipSocketAddress*) base)->Sockaddr;
}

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

static inline struct sockaddr_in6* SolidSyslogLwipSocketAddress_AsSockaddrIn6(struct SolidSyslogAddress* base)
{
    return (struct sockaddr_in6*) &((struct SolidSyslogLwipSocketAddress*) base)->Sockaddr;
}

static inline const struct sockaddr_in6* SolidSyslogLwipSocketAddress_AsConstSockaddrIn6(
    const struct SolidSyslogAddress* base
)
{
    return (const struct sockaddr_in6*) &((const struct SolidSyslogLwipSocketAddress*) base)->Sockaddr;
}

static inline bool SolidSyslogLwipSocketAddress_IsIpv6(const struct SolidSyslogAddress* base)
{
    return ((const struct SolidSyslogLwipSocketAddress*) base)->Sockaddr.ss_family == (sa_family_t) AF_INET6;
}

static inline socklen_t SolidSyslogLwipSocketAddress_Length(const struct SolidSyslogAddress* base)
{
    return SolidSyslogLwipSocketAddress_IsIpv6(base) ? (socklen_t) sizeof(struct sockaddr_in6)
                                                     : (socklen_t) sizeof(struct sockaddr_in);
}

#else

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
