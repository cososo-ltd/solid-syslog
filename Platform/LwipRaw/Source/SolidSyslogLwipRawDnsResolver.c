/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "lwip/opt.h"

/* This component requires lwIP built with DNS. */
#if LWIP_DNS

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipRawAddressPrivate.h"
#include "SolidSyslogLwipRawDnsResolverErrors.h"
#include "SolidSyslogLwipRawDnsResolverPrivate.h"
#include "SolidSyslogLwipRawMarshalPrivate.h"
#include "SolidSyslogLwipRawZonePrivate.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogTunables.h"
#include "lwip/dns.h"
#include "lwip/err.h"
#include "lwip/ip4_addr.h"
#include "lwip/ip6_addr.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"

const struct SolidSyslogErrorSource SolidSyslogLwipRawDnsResolverErrorSource = {
    "LwipRawDnsResolver",
    SolidSyslogResolverErrors_Name
};

struct SolidSyslogAddress;

/* Per-resolve parameters carried across the marshal hops. The lookup
 * call runs on the lwIP-owning thread; its immediate return code comes back in
 * Err. The async-completion result is published the same way: DoPublishResult
 * runs on the lwIP thread, copies the resolved address into Destination, and
 * reports the outcome in Resolved - so the multi-byte ResolvedIp / ResolvedOk
 * fields the dns_found_callback wrote are read on the thread that wrote them
 * (race-free, with the marshal providing the cross-thread barrier) rather than
 * on the caller's thread off the back of the volatile Done flag. One struct so
 * the void*-context recovery has a single cast site. */
struct LwipRawDnsResolverCall
{
    struct SolidSyslogLwipRawDnsResolver* Self;
    const char* Host;
    struct SolidSyslogLwipRawAddress* Destination;
    uint16_t Port;
    enum SolidSyslogAddressChoice Choice;
    bool AskedOutOfOrder;
    err_t Err;
    bool Resolved;
};

static bool LwipRawDnsResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
);

static inline struct SolidSyslogLwipRawDnsResolver* LwipRawDnsResolver_SelfFromBase(struct SolidSyslogResolver* base);
static inline struct LwipRawDnsResolverCall* LwipRawDnsResolverCallFromContext(void* context);
static void LwipRawDnsResolver_LookUp(struct LwipRawDnsResolverCall* call);
static void LwipRawDnsResolver_DoGetHostByName(void* context);
static u8_t LwipRawDnsResolver_AddressTypeToAsk(void);
#if LWIP_IPV4 && LWIP_IPV6
static inline bool LwipRawDnsResolver_HasIpv4Address(const struct netif* netif);
static bool LwipRawDnsResolver_HasIpv6Address(const struct netif* netif);
#endif
static u8_t LwipRawDnsResolver_TypeChosen(u8_t ownOrder, const struct LwipRawDnsResolverCall* call);
#if LWIP_IPV4 && LWIP_IPV6
static inline bool LwipRawDnsResolver_IsOneFamily(u8_t type);
static inline u8_t LwipRawDnsResolver_TypeOf(const ip_addr_t* address);
static inline u8_t LwipRawDnsResolver_OtherTypeFrom(const ip_addr_t* address);
#endif
static void LwipRawDnsResolver_Publish(struct LwipRawDnsResolverCall* call, const ip_addr_t* answer);
static void LwipRawDnsResolver_FoundCallback(const char* name, const ip_addr_t* ipaddr, void* arg);
static bool LwipRawDnsResolver_WaitForCallback(struct SolidSyslogLwipRawDnsResolver* self);
static void LwipRawDnsResolver_DoPublishResult(void* context);

void SolidSyslogLwipRawDnsResolver_Initialise(
    struct SolidSyslogResolver* base,
    const struct SolidSyslogLwipRawDnsResolverConfig* config
)
{
    struct SolidSyslogLwipRawDnsResolver* self = LwipRawDnsResolver_SelfFromBase(base);
    base->Resolve = LwipRawDnsResolver_Resolve;
    self->Config = *config;
    self->Done = false;
    self->ResolvedOk = false;
}

void SolidSyslogLwipRawDnsResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy resolves cleanly to a failed-lookup error path
     * rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: port and choice are positional, distinct semantics
static bool LwipRawDnsResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
)
{
    (void) transport;

    struct LwipRawDnsResolverCall call = {
        .Self = LwipRawDnsResolver_SelfFromBase(base),
        .Host = host,
        .Destination = SolidSyslogLwipRawAddress_As(result),
        .Port = port,
        .Choice = choice,
        .AskedOutOfOrder = false,
        .Err = ERR_OK,
        .Resolved = false,
    };

    LwipRawDnsResolver_LookUp(&call);

    /* A name not found in a family it is asked for in alone is asked for once
     * more in the stack's own order, so a host with one address gives it
     * whatever the choice. */
    if (!call.Resolved && call.AskedOutOfOrder)
    {
        call.Choice = SOLIDSYSLOG_ADDRESS_CHOICE_FIRST;
        LwipRawDnsResolver_LookUp(&call);
    }

    return call.Resolved;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

static void LwipRawDnsResolver_LookUp(struct LwipRawDnsResolverCall* call)
{
    struct SolidSyslogLwipRawDnsResolver* self = call->Self;
    self->Done = false;
    self->ResolvedOk = false;

    /* The lookup touches lwIP core state, so it must run under the marshal
     * hop. */
    SolidSyslogLwipRaw_Marshal(LwipRawDnsResolver_DoGetHostByName, call);

    if (call->Err == ERR_OK)
    {
        /* Synchronous hit: an address as written, DNS cache, or local hostlist -
         * ResolvedIp was written under the marshal hop above and the
         * found_callback never fired, so reading it here (ordered after the
         * marshal returned) is safe and on a single thread. */
        LwipRawDnsResolver_Publish(call, &self->ResolvedIp);
    }
    else if (call->Err == ERR_INPROGRESS)
    {
        /* Query queued: bound-spin on the caller's thread until the
         * dns_found_callback signals completion via the volatile Done flag (or
         * the deadline passes). The callback wrote the multi-byte ResolvedIp /
         * ResolvedOk on the lwIP thread, so the authoritative read + publish runs
         * back on that thread via DoPublishResult - never off the volatile flag
         * on the caller's thread, which would be an unsynchronised data race. */
        if (LwipRawDnsResolver_WaitForCallback(self))
        {
            SolidSyslogLwipRaw_Marshal(LwipRawDnsResolver_DoPublishResult, call);
        }
    }
    else
    {
        /* ERR_ARG / any other immediate rejection - Resolved stays false.
         * Terminating else per MISRA 15.7. */
    }
}

/* Whichever family lwIP answered in: the datagram and the stream send to
 * either. */
static void LwipRawDnsResolver_Publish(struct LwipRawDnsResolverCall* call, const ip_addr_t* answer)
{
    call->Destination->Ip = *answer;
    call->Destination->Port = call->Port;
    call->Resolved = true;
}

static void LwipRawDnsResolver_DoGetHostByName(void* context)
{
    struct LwipRawDnsResolverCall* call = LwipRawDnsResolverCallFromContext(context);
    struct SolidSyslogLwipRawDnsResolver* self = call->Self;
    /* lwIP's parse takes a zone that names no interface as no zone at all.
     * That host is refused here, as an argument lwIP should not be given. */
    call->Err = ERR_ARG;
    if (LwipRawZone_IsKnown(call->Host))
    {
        /* An address is taken as written. */
        if (ipaddr_aton(call->Host, &self->ResolvedIp) != 0)
        {
            call->Err = ERR_OK;
        }
        else
        {
            u8_t ownOrder = LwipRawDnsResolver_AddressTypeToAsk();
            u8_t type = LwipRawDnsResolver_TypeChosen(ownOrder, call);
            call->AskedOutOfOrder = (type != ownOrder);
            call->Err =
                dns_gethostbyname_addrtype(call->Host, &self->ResolvedIp, LwipRawDnsResolver_FoundCallback, self, type);
        }
    }
}

#if LWIP_IPV4 && LWIP_IPV6

/* The one family the device has an address in. With an address in both, or in
 * neither, the order is the stack's own, LWIP_DNS_ADDRTYPE_DEFAULT: left
 * alone, IPv4 first. Runs under the marshal hop, the interface list being core
 * state. */
static u8_t LwipRawDnsResolver_AddressTypeToAsk(void)
{
    bool hasIpv4 = false;
    bool hasIpv6 = false;
    const struct netif* netif = NULL;

    NETIF_FOREACH(netif)
    {
        if (LwipRawDnsResolver_HasIpv4Address(netif))
        {
            hasIpv4 = true;
        }
        if (LwipRawDnsResolver_HasIpv6Address(netif))
        {
            hasIpv6 = true;
        }
    }

    u8_t type = LWIP_DNS_ADDRTYPE_DEFAULT;

    if (hasIpv4 != hasIpv6)
    {
        type = hasIpv4 ? LWIP_DNS_ADDRTYPE_IPV4 : LWIP_DNS_ADDRTYPE_IPV6;
    }

    return type;
}

static inline bool LwipRawDnsResolver_HasIpv4Address(const struct netif* netif)
{
    const ip4_addr_t* address = netif_ip4_addr(netif);

    return !ip4_addr_isany_val(*address) && !ip4_addr_isloopback(address);
}

/* An address that leaves the link: valid, and neither link-local nor loopback. */
static bool LwipRawDnsResolver_HasIpv6Address(const struct netif* netif)
{
    bool found = false;

    for (size_t index = 0U; (index < (size_t) LWIP_IPV6_NUM_ADDRESSES) && !found; index++)
    {
        const ip6_addr_t* address = netif_ip6_addr(netif, index);

        found = ip6_addr_isvalid(netif_ip6_addr_state(netif, index)) && !ip6_addr_islinklocal(address) &&
                !ip6_addr_isloopback(address);
    }

    return found;
}

/* The stack answers a name with one address, so one family asked for alone
 * stands for an address: the family of the one last given to have it again,
 * the other family to have the next. */
static u8_t LwipRawDnsResolver_TypeChosen(u8_t ownOrder, const struct LwipRawDnsResolverCall* call)
{
    u8_t type = ownOrder;

    if (LwipRawDnsResolver_IsOneFamily(ownOrder) || (call->Choice == SOLIDSYSLOG_ADDRESS_CHOICE_FIRST))
    {
        /* The one family there is to ask for, or the stack's own order. */
    }
    else if (call->Choice == SOLIDSYSLOG_ADDRESS_CHOICE_SAME)
    {
        type = LwipRawDnsResolver_TypeOf(&call->Destination->Ip);
    }
    else
    {
        type = LwipRawDnsResolver_OtherTypeFrom(&call->Destination->Ip);
    }

    return type;
}

static inline bool LwipRawDnsResolver_IsOneFamily(u8_t type)
{
    return (type == LWIP_DNS_ADDRTYPE_IPV4) || (type == LWIP_DNS_ADDRTYPE_IPV6);
}

static inline u8_t LwipRawDnsResolver_TypeOf(const ip_addr_t* address)
{
    return IP_IS_V6(address) ? LWIP_DNS_ADDRTYPE_IPV6 : LWIP_DNS_ADDRTYPE_IPV4;
}

static inline u8_t LwipRawDnsResolver_OtherTypeFrom(const ip_addr_t* address)
{
    return IP_IS_V6(address) ? LWIP_DNS_ADDRTYPE_IPV4 : LWIP_DNS_ADDRTYPE_IPV6;
}

#else

/* A stack built for one family has one to ask for. */
static u8_t LwipRawDnsResolver_AddressTypeToAsk(void)
{
    return LWIP_DNS_ADDRTYPE_DEFAULT;
}

/* And so whatever the choice. */
static u8_t LwipRawDnsResolver_TypeChosen(u8_t ownOrder, const struct LwipRawDnsResolverCall* call)
{
    (void) call;
    return ownOrder;
}

#endif /* LWIP_IPV4 && LWIP_IPV6 */

/* lwIP fires this on the tcpip thread when an async lookup completes. ipaddr is
 * the resolved address, or NULL on failure. Touches no lwIP API, so it needs no
 * marshalling; sets the flags the bounded spin (WaitForCallback) polls. */
static void LwipRawDnsResolver_FoundCallback(const char* name, const ip_addr_t* ipaddr, void* arg)
{
    (void) name;
    struct SolidSyslogLwipRawDnsResolver* self = (struct SolidSyslogLwipRawDnsResolver*) arg;
    if (ipaddr != NULL)
    {
        self->ResolvedIp = *ipaddr;
        self->ResolvedOk = true;
    }
    self->Done = true;
}

/* Bounded async-resolve spin: each iteration sleeps via the integrator-injected
 * Sleep so lwIP's DNS timer / RX paths get cycles to advance the query. Runs on
 * the caller's thread - never the lwIP thread. Exits when the callback has set
 * the volatile Done flag (success or NULL-delivery failure) or the deadline
 * elapses (timeout). Returns whether completion was observed; the authoritative
 * success/address read happens under the marshal in DoPublishResult, so this
 * deliberately does NOT read the non-volatile ResolvedOk / ResolvedIp here. */
static bool LwipRawDnsResolver_WaitForCallback(struct SolidSyslogLwipRawDnsResolver* self)
{
    const uint32_t pollMs = (uint32_t) SOLIDSYSLOG_LWIP_RAW_DNS_RESOLVE_POLL_MS;
    const uint32_t deadlineMs = (uint32_t) SOLIDSYSLOG_DNS_RESOLVE_TIMEOUT_MS;
    uint32_t elapsedMs = 0U;
    while (!self->Done && (elapsedMs < deadlineMs))
    {
        self->Config.Sleep(pollMs);
        elapsedMs += pollMs;
    }
    if (!self->Done)
    {
        LwipRawDnsResolver_Report(
            SOLIDSYSLOG_SEVERITY_WARNING,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_RESOLVE_TIMEOUT
        );
    }
    return self->Done;
}

/* Marshalled result read for the async path: runs on the lwIP thread (the same
 * thread the dns_found_callback wrote ResolvedOk / ResolvedIp on), so the read
 * is race-free and the marshal hop carries the cross-thread happens-before that
 * the volatile Done flag alone cannot. Publishes into the caller-owned
 * Destination and reports the outcome in Resolved (read after the marshal
 * returns, ordered by it). */
static void LwipRawDnsResolver_DoPublishResult(void* context)
{
    struct LwipRawDnsResolverCall* call = LwipRawDnsResolverCallFromContext(context);
    struct SolidSyslogLwipRawDnsResolver* self = call->Self;
    if (self->ResolvedOk)
    {
        LwipRawDnsResolver_Publish(call, &self->ResolvedIp);
    }
}

static inline struct SolidSyslogLwipRawDnsResolver* LwipRawDnsResolver_SelfFromBase(struct SolidSyslogResolver* base)
{
    return (struct SolidSyslogLwipRawDnsResolver*) base;
}

static inline struct LwipRawDnsResolverCall* LwipRawDnsResolverCallFromContext(void* context)
{
    return (struct LwipRawDnsResolverCall*) context;
}

#else

/* ISO C forbids an empty translation unit. */
typedef int LwipRawDnsResolver_EmptyTranslationUnit;

#endif /* LWIP_DNS */
