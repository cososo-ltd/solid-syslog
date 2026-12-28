/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGPOSIXADDRESSPRIVATE_H
#define SOLIDSYSLOGPOSIXADDRESSPRIVATE_H

#include "SolidSyslogError.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogPosixAddressErrors.h"

#include <netinet/in.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>

struct SolidSyslogAddress;

/* One slot sized for the larger family. An IPv4 destination is copied into
 * its leading bytes and an IPv6 one fills it; the family every sockaddr
 * starts with says which is held, and is zero until a resolver has written. */
struct SolidSyslogPosixAddress
{
    struct sockaddr_in6 Sockaddr;
};

void SolidSyslogPosixAddress_Initialise(struct SolidSyslogAddress* base);
void SolidSyslogPosixAddress_Cleanup(struct SolidSyslogAddress* base);

static inline struct sockaddr_in6* SolidSyslogPosixAddress_AsSockaddrIn6(struct SolidSyslogAddress* base)
{
    return &((struct SolidSyslogPosixAddress*) base)->Sockaddr;
}

static inline const struct sockaddr_in6* SolidSyslogPosixAddress_AsConstSockaddrIn6(
    const struct SolidSyslogAddress* base
)
{
    return &((const struct SolidSyslogPosixAddress*) base)->Sockaddr;
}

/* An IPv4 destination is copied in as bytes. The slot is declared as the
 * larger family's type, and C defines no access to it through an lvalue of
 * the smaller one; a copy is defined, and leaves the family where every
 * sockaddr keeps it. */
static inline void SolidSyslogPosixAddress_SetSockaddrIn(
    struct SolidSyslogAddress* base,
    const struct sockaddr_in* value
)
{
    (void) memcpy(SolidSyslogPosixAddress_AsSockaddrIn6(base), value, sizeof(*value));
}

/* What connect and sendto take, whichever family is held. */
static inline const struct sockaddr* SolidSyslogPosixAddress_AsConstSockaddr(const struct SolidSyslogAddress* base)
{
    return (const struct sockaddr*) &((const struct SolidSyslogPosixAddress*) base)->Sockaddr;
}

static inline bool SolidSyslogPosixAddress_IsIpv6(const struct SolidSyslogAddress* base)
{
    return SolidSyslogPosixAddress_AsConstSockaddrIn6(base)->sin6_family == (sa_family_t) AF_INET6;
}

/* Anything that is not IPv6 is taken as IPv4, so an address no resolver has
 * written behaves as it did when IPv4 was the only family. */
static inline int SolidSyslogPosixAddress_Family(const struct SolidSyslogAddress* base)
{
    return SolidSyslogPosixAddress_IsIpv6(base) ? AF_INET6 : AF_INET;
}

static inline socklen_t SolidSyslogPosixAddress_Length(const struct SolidSyslogAddress* base)
{
    return SolidSyslogPosixAddress_IsIpv6(base) ? (socklen_t) sizeof(struct sockaddr_in6)
                                                : (socklen_t) sizeof(struct sockaddr_in);
}

static inline void PosixAddress_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogAddressErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogPosixAddressErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGPOSIXADDRESSPRIVATE_H */
