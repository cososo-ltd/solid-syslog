/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/* Link-time stand-ins for the stack entry points upstream lwIP's address
 * parsers reference but never reach from a parse. ip.c supplies the
 * dual-stack ipaddr_aton alongside ip_input, which dispatches to the two
 * families' input paths. No test parses a packet, so each stub answers as if
 * the stack were empty. The interface lookup a zoned IPv6 literal makes is
 * reached, and is LwipNetifFake's. */

#include <stddef.h>

#include "lwip/err.h"
#include "lwip/ip4.h"
#include "lwip/ip6.h"
#include "lwip/netif.h"
#include "lwip/pbuf.h"

err_t ip4_input(struct pbuf* p, struct netif* inp)
{
    (void) p;
    (void) inp;
    return ERR_IF;
}

err_t ip6_input(struct pbuf* p, struct netif* inp)
{
    (void) p;
    (void) inp;
    return ERR_IF;
}
