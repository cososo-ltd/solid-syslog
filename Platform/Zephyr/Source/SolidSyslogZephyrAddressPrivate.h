/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRADDRESSPRIVATE_H
#define SOLIDSYSLOGZEPHYRADDRESSPRIVATE_H

#include <zephyr/net/net_ip.h>

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "SolidSyslogError.h"
#include "SolidSyslogZephyrAddressErrors.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogAddress;

/* One slot sized for the larger family, which Zephyr declares whichever
 * families the build has. An IPv4 destination is copied into its leading
 * bytes and an IPv6 one fills it; the family every socket address starts with
 * says which is held, and is zero until a resolver has written. */
struct SolidSyslogZephyrAddress
{
    struct net_sockaddr_in6 Sockaddr;
};

void SolidSyslogZephyrAddress_Initialise(struct SolidSyslogAddress* base);
void SolidSyslogZephyrAddress_Cleanup(struct SolidSyslogAddress* base);

static inline struct net_sockaddr_in6* SolidSyslogZephyrAddress_AsSockaddrIn6(struct SolidSyslogAddress* base)
{
    return &((struct SolidSyslogZephyrAddress*) base)->Sockaddr;
}

static inline const struct net_sockaddr_in6* SolidSyslogZephyrAddress_AsConstSockaddrIn6(
    const struct SolidSyslogAddress* base
)
{
    return &((const struct SolidSyslogZephyrAddress*) base)->Sockaddr;
}

/* An IPv4 destination is copied in as bytes. The slot is declared as the
 * larger family's type, and C defines no access to it through an lvalue of
 * the smaller one; a copy is defined, and leaves the family where every
 * socket address keeps it. */
static inline void SolidSyslogZephyrAddress_SetSockaddrIn(
    struct SolidSyslogAddress* base,
    const struct net_sockaddr_in* value
)
{
    (void) memcpy(SolidSyslogZephyrAddress_AsSockaddrIn6(base), value, sizeof(*value));
}

/* What zsock_connect and zsock_sendto take, whichever family is held. */
static inline const struct net_sockaddr* SolidSyslogZephyrAddress_AsConstSockaddr(const struct SolidSyslogAddress* base)
{
    return (const struct net_sockaddr*) &((const struct SolidSyslogZephyrAddress*) base)->Sockaddr;
}

static inline bool SolidSyslogZephyrAddress_IsIpv6(const struct SolidSyslogAddress* base)
{
    return SolidSyslogZephyrAddress_AsConstSockaddrIn6(base)->sin6_family == (net_sa_family_t) NET_AF_INET6;
}

/* Anything that is not IPv6 is taken as IPv4, so an address no resolver has
 * written behaves as it did when IPv4 was the only family. */
static inline int SolidSyslogZephyrAddress_Family(const struct SolidSyslogAddress* base)
{
    return SolidSyslogZephyrAddress_IsIpv6(base) ? NET_AF_INET6 : NET_AF_INET;
}

static inline net_socklen_t SolidSyslogZephyrAddress_Length(const struct SolidSyslogAddress* base)
{
    return SolidSyslogZephyrAddress_IsIpv6(base) ? (net_socklen_t) sizeof(struct net_sockaddr_in6)
                                                 : (net_socklen_t) sizeof(struct net_sockaddr_in);
}

static inline void ZephyrAddress_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogAddressErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrAddressErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRADDRESSPRIVATE_H */
