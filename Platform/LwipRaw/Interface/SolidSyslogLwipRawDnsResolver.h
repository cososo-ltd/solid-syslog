/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The lwIP Raw resolver for a collector named by name, resolving names and
 *  numeric addresses alike.
 *
 *  Choosing between the two: this one where the endpoint may be a name, since a
 *  literal, a DNS-cache hit and a local-hostlist entry all resolve through it
 *  too; SolidSyslogLwipRawResolver.h where the endpoint is always an address,
 *  which needs neither LWIP_DNS nor a Sleep. A build wires whichever one its
 *  deployment needs.
 *
 *  Resolve wraps lwIP's asynchronous dns_gethostbyname_addrtype, which touches
 *  lwIP core state and so runs under the SolidSyslogLwipRaw_Marshal hop. It
 *  bridges that async call to the synchronous Resolve contract on the caller's
 *  thread:
 *
 *  - An address given as the host is taken as written, with no lookup.
 *  - An ERR_OK synchronous hit (DNS cache, local hostlist) resolves
 *    immediately.
 *  - An ERR_INPROGRESS queued query spins on the caller's thread - sleeping via
 *    the config's Sleep so lwIP's DNS timer / RX paths get cycles - until the
 *    dns_found_callback fires or the deadline passes. The authoritative address
 *    read then runs back under the marshal hop (the thread the callback wrote
 *    on), never off the volatile completion flag.
 *  - Any other immediate rejection, or the deadline elapsing, fails the Resolve
 *    so the caller's unresolved-host error path runs.
 *
 *  The answer is stored in whichever family lwIP gives it. On a stack built for
 *  both, a name is asked for only in a family the device has an address in, an
 *  IPv6 link-local address or a loopback address not counting. With an address
 *  in both, or in neither, the order is the stack's LWIP_DNS_ADDRTYPE_DEFAULT:
 *  left at lwIP's default, IPv4 first. lwIP answers a name with one address,
 *  so where the order is one of both families an address other than the first
 *  is asked for in one family alone: the family of the address last given to
 *  have that one again, the other family to have the next. A lookup in one
 *  family alone that fails is made once more in the stack's order, a second
 *  lookup with a deadline of its own, so a host with one address gives it
 *  whatever the choice.
 *
 *  An IPv6 literal that names its zone, "fe80::1%en0", carries the interface's
 *  index with it from lwIP 2.2.0. One whose zone names no interface the stack
 *  has fails the Resolve without lwIP being asked, which would take the address
 *  and drop the zone.
 *
 *  The transport is ignored. Requires LWIP_DNS=1. See docs/platforms/lwipraw/setup.md. */
#ifndef SOLIDSYSLOGLWIPRAWDNSRESOLVER_H
#define SOLIDSYSLOGLWIPRAWDNSRESOLVER_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogSleep.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogResolver;

    /** Tunes SolidSyslogLwipRawDnsResolver's bounded async-resolve spin. */
    struct SolidSyslogLwipRawDnsResolverConfig
    {
        /** Required; each spin iteration sleeps through it so lwIP can advance the
         *  query. A NULL is reported at SolidSyslogLwipRawDnsResolver_Create. */
        SolidSyslogSleepFunction Sleep;
    };

    /** Draw a resolver from the pool; the config's Sleep drives the bounded spin
     *  (deadline SOLIDSYSLOG_DNS_RESOLVE_TIMEOUT_MS, poll
     *  SOLIDSYSLOG_LWIP_RAW_DNS_RESOLVE_POLL_MS). A NULL config or a NULL Sleep is
     *  reported and falls back to the shared NullResolver, as does an exhausted
     *  pool. */
    struct SolidSyslogResolver* SolidSyslogLwipRawDnsResolver_Create(
        const struct SolidSyslogLwipRawDnsResolverConfig* config
    );
    /** Release the pool slot. */
    void SolidSyslogLwipRawDnsResolver_Destroy(struct SolidSyslogResolver * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGLWIPRAWDNSRESOLVER_H */
