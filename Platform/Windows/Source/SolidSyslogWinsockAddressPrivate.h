/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGWINSOCKADDRESSPRIVATE_H
#define SOLIDSYSLOGWINSOCKADDRESSPRIVATE_H

#include "SolidSyslogError.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogWinsockAddressErrors.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <winsock2.h>
#include <ws2tcpip.h>

struct SolidSyslogAddress;

/* One slot sized for the larger family. An IPv4 destination is copied into
 * its leading bytes and an IPv6 one fills it; the family every sockaddr
 * starts with says which is held, and is zero until a resolver has written. */
struct SolidSyslogWinsockAddress
{
    struct sockaddr_in6 Sockaddr;
};

void SolidSyslogWinsockAddress_Initialise(struct SolidSyslogAddress* base);
void SolidSyslogWinsockAddress_Cleanup(struct SolidSyslogAddress* base);

static inline struct sockaddr_in6* SolidSyslogWinsockAddress_AsSockaddrIn6(struct SolidSyslogAddress* base)
{
    return &((struct SolidSyslogWinsockAddress*) base)->Sockaddr;
}

static inline const struct sockaddr_in6* SolidSyslogWinsockAddress_AsConstSockaddrIn6(
    const struct SolidSyslogAddress* base
)
{
    return &((const struct SolidSyslogWinsockAddress*) base)->Sockaddr;
}

/* An IPv4 destination is copied in as bytes. The slot is declared as the
 * larger family's type, and C defines no access to it through an lvalue of
 * the smaller one; a copy is defined, and leaves the family where every
 * sockaddr keeps it. */
static inline void SolidSyslogWinsockAddress_SetSockaddrIn(
    struct SolidSyslogAddress* base,
    const struct sockaddr_in* value
)
{
    (void) memcpy(SolidSyslogWinsockAddress_AsSockaddrIn6(base), value, sizeof(*value));
}

/* What connect and sendto take, whichever family is held. */
static inline const struct sockaddr* SolidSyslogWinsockAddress_AsConstSockaddr(const struct SolidSyslogAddress* base)
{
    return (const struct sockaddr*) &((const struct SolidSyslogWinsockAddress*) base)->Sockaddr;
}

static inline bool SolidSyslogWinsockAddress_IsIpv6(const struct SolidSyslogAddress* base)
{
    return SolidSyslogWinsockAddress_AsConstSockaddrIn6(base)->sin6_family == (ADDRESS_FAMILY) AF_INET6;
}

/* Anything that is not IPv6 is taken as IPv4, so an address no resolver has
 * written behaves as it did when IPv4 was the only family. */
static inline int SolidSyslogWinsockAddress_Family(const struct SolidSyslogAddress* base)
{
    return SolidSyslogWinsockAddress_IsIpv6(base) ? AF_INET6 : AF_INET;
}

static inline int SolidSyslogWinsockAddress_Length(const struct SolidSyslogAddress* base)
{
    return SolidSyslogWinsockAddress_IsIpv6(base) ? (int) sizeof(struct sockaddr_in6)
                                                  : (int) sizeof(struct sockaddr_in);
}

static inline void WinsockAddress_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogAddressErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogWinsockAddressErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGWINSOCKADDRESSPRIVATE_H */
