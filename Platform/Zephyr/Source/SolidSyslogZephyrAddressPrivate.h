/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRADDRESSPRIVATE_H
#define SOLIDSYSLOGZEPHYRADDRESSPRIVATE_H

#include <zephyr/net/net_ip.h>

#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogZephyrAddressErrors.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogAddress;

struct SolidSyslogZephyrAddress
{
    struct net_sockaddr_in Sockaddr;
};

void SolidSyslogZephyrAddress_Initialise(struct SolidSyslogAddress* base);
void SolidSyslogZephyrAddress_Cleanup(struct SolidSyslogAddress* base);

static inline struct net_sockaddr_in* SolidSyslogZephyrAddress_AsSockaddrIn(struct SolidSyslogAddress* base)
{
    return &((struct SolidSyslogZephyrAddress*) base)->Sockaddr;
}

static inline const struct net_sockaddr_in* SolidSyslogZephyrAddress_AsConstSockaddrIn(
    const struct SolidSyslogAddress* base
)
{
    return &((const struct SolidSyslogZephyrAddress*) base)->Sockaddr;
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
