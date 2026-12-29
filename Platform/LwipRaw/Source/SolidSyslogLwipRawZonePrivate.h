/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGLWIPRAWZONEPRIVATE_H
#define SOLIDSYSLOGLWIPRAWZONEPRIVATE_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lwip/netif.h"

static inline bool LwipRawZone_HoldsAnInterfaceName(const char* zone);

/* An IPv6 literal may name the interface its address belongs to, as in
 * "fe80::1%en0". lwIP looks that interface up by name as it parses, and where
 * it finds none it answers with the address and no zone, which the stack then
 * sends through whichever interface it routes by. So a host that names a zone
 * is taken only where the stack has an interface of that name; one that names
 * none is not this function's business, and passes.
 *
 * netif_find reads the list of interfaces, which is core state: call this on
 * the thread that owns the stack. */
static inline bool LwipRawZone_IsKnown(const char* host)
{
    const char* mark = strchr(host, '%');
    bool isKnown = true;
    if (mark != NULL)
    {
        const char* zone = &mark[1];
        isKnown = LwipRawZone_HoldsAnInterfaceName(zone) && (netif_find(zone) != NULL);
    }
    return isKnown;
}

/* lwIP names an interface with two letters and its number, and netif_find
 * reads the number without first asking whether the name is long enough to
 * have one. A zone shorter than the two letters is no interface's name, and
 * is not handed over. */
static inline bool LwipRawZone_HoldsAnInterfaceName(const char* zone)
{
    return (zone[0] != '\0') && (zone[1] != '\0');
}

#endif /* SOLIDSYSLOGLWIPRAWZONEPRIVATE_H */
