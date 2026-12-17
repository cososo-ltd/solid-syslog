/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrResolver.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNullResolver.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogResolverCategories.h"
#include "SolidSyslogResolverDefinition.h"
#include "SolidSyslogTransport.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrResolverErrors.h"
#include "SolidSyslogZephyrResolverPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrResolverErrorSource = {
    "ZephyrResolver",
    SolidSyslogResolverErrors_Name
};

struct SolidSyslogAddress;

enum
{
    ZEPHYR_GETADDRINFO_SUCCESS = 0
};

static bool ZephyrResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
);

static inline int ZephyrResolver_MapTransport(enum SolidSyslogTransport transport);
static inline bool ZephyrResolver_IsFamilyRefusal(int lookup);
static inline bool ZephyrResolver_IsIpv4(const struct zsock_addrinfo* info);

void SolidSyslogZephyrResolver_Initialise(struct SolidSyslogResolver* base)
{
    base->Resolve = ZephyrResolver_Resolve;
}

void SolidSyslogZephyrResolver_Cleanup(struct SolidSyslogResolver* base)
{
    /* Overwrite the abstract base with the shared NullResolver vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullResolver_Get();
}

static bool ZephyrResolver_Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    struct SolidSyslogAddress* result
)
{
    (void) base;
    /* IPv4 only, which is what the address the transports send to can carry. */
    struct zsock_addrinfo hints = {0};
    hints.ai_family = NET_AF_INET;
    hints.ai_socktype = ZephyrResolver_MapTransport(transport);
    struct zsock_addrinfo* info = NULL;
    bool resolved = false;
    int lookup = zsock_getaddrinfo(host, NULL, &hints, &info);
    bool isFamilyUnsupported = ZephyrResolver_IsFamilyRefusal(lookup);
    if (lookup == ZEPHYR_GETADDRINFO_SUCCESS)
    {
        if (ZephyrResolver_IsIpv4(info) == true)
        {
            struct net_sockaddr_in* sin = SolidSyslogZephyrAddress_AsSockaddrIn(result);
            *sin = *net_sin(info->ai_addr);
            sin->sin_port = net_htons(port);
            resolved = true;
        }
        else
        {
            isFamilyUnsupported = true;
        }
        /* Freed on both paths: the answer is the kernel heap's. */
        zsock_freeaddrinfo(info);
    }
    if (isFamilyUnsupported == true)
    {
        ZephyrResolver_Report(
            SOLIDSYSLOG_SEVERITY_ERROR,
            SOLIDSYSLOG_CAT_RESOLVER_RESOLVE_FAILED,
            SOLIDSYSLOG_RESOLVER_ERROR_ADDRESS_FAMILY_UNSUPPORTED
        );
    }
    return resolved;
}

static inline int ZephyrResolver_MapTransport(enum SolidSyslogTransport transport)
{
    int socktype = NET_SOCK_DGRAM;
    if (transport == SOLIDSYSLOG_TRANSPORT_TCP)
    {
        socktype = NET_SOCK_STREAM;
    }
    return socktype;
}

/* Zephyr's socket layer and its DNS resolver each have a code for a family
 * they will not serve. */
static inline bool ZephyrResolver_IsFamilyRefusal(int lookup)
{
    return (lookup == DNS_EAI_ADDRFAMILY) || (lookup == DNS_EAI_FAMILY);
}

static inline bool ZephyrResolver_IsIpv4(const struct zsock_addrinfo* info)
{
    return (info->ai_family == NET_AF_INET);
}
