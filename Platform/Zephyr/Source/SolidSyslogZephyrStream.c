/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrStream.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/fdtable.h>

#include "SolidSyslogError.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogStreamDefinition.h"
#include "SolidSyslogTcpStreamErrors.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrStreamErrors.h"
#include "SolidSyslogZephyrStreamPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrStreamErrorSource = {
    "ZephyrStream",
    SolidSyslogTcpStreamErrors_Name
};

struct SolidSyslogAddress;

static uint32_t ZephyrStream_NullConnectTimeoutGetter(void* context);
static inline bool ZephyrStream_ConfigProvidesGetter(const struct SolidSyslogZephyrStreamConfig* config);
static bool ZephyrStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr);
static int ZephyrStream_ResolveConnectTimeoutMs(const struct SolidSyslogZephyrStream* self);

static inline struct SolidSyslogZephyrStream* ZephyrStream_SelfFromBase(struct SolidSyslogStream* base);

void SolidSyslogZephyrStream_Initialise(
    struct SolidSyslogStream* base,
    const struct SolidSyslogZephyrStreamConfig* config
)
{
    struct SolidSyslogZephyrStream* self = ZephyrStream_SelfFromBase(base);
    *base = *SolidSyslogNullStream_Get();
    base->Open = ZephyrStream_Open;
    self->Config.GetConnectTimeoutMs = ZephyrStream_NullConnectTimeoutGetter;
    self->Config.ConnectTimeoutContext = NULL;
    if (ZephyrStream_ConfigProvidesGetter(config) == true)
    {
        self->Config = *config;
    }
}

static inline bool ZephyrStream_ConfigProvidesGetter(const struct SolidSyslogZephyrStreamConfig* config)
{
    return (config != NULL) && (config->GetConnectTimeoutMs != NULL);
}

static inline struct SolidSyslogZephyrStream* ZephyrStream_SelfFromBase(struct SolidSyslogStream* base)
{
    return (struct SolidSyslogZephyrStream*) base;
}

/* Null Object substituted when the integrator installs no getter - the bounded
 * wait then has one code path whether or not runtime tuning was wired. */
static uint32_t ZephyrStream_NullConnectTimeoutGetter(void* context)
{
    (void) context;
    return (uint32_t) SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS;
}

void SolidSyslogZephyrStream_Cleanup(struct SolidSyslogStream* base)
{
    /* Overwrite the abstract base with the shared NullStream vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullStream_Get();
}

static bool ZephyrStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr)
{
    const struct SolidSyslogZephyrStream* self = ZephyrStream_SelfFromBase(base);
    const struct net_sockaddr_in* sin = SolidSyslogZephyrAddress_AsConstSockaddrIn(addr);
    int fd = zsock_socket(NET_AF_INET, NET_SOCK_STREAM, NET_IPPROTO_TCP);
    (void) zsock_fcntl(fd, ZVFS_F_SETFL, ZVFS_O_NONBLOCK);
    int rc = zsock_connect(fd, (const struct net_sockaddr*) sin, (net_socklen_t) sizeof(*sin));
    /* Read at once: MISRA 22.10 allows no library call between the function
     * that sets errno and the test of it. */
    int connectErrno = (rc < 0) ? errno : 0;
    if (connectErrno == EINPROGRESS)
    {
        struct zsock_pollfd waited = {.fd = fd, .events = ZSOCK_POLLOUT, .revents = 0};
        (void) zsock_poll(&waited, 1, ZephyrStream_ResolveConnectTimeoutMs(self));
        int deferred = 0;
        net_socklen_t deferredSize = (net_socklen_t) sizeof(deferred);
        (void) zsock_getsockopt(fd, ZSOCK_SOL_SOCKET, ZSOCK_SO_ERROR, &deferred, &deferredSize);
    }
    return true;
}

/* Read on every attempt, so a runtime-tunable value takes effect on the next
 * reconnect. */
static int ZephyrStream_ResolveConnectTimeoutMs(const struct SolidSyslogZephyrStream* self)
{
    uint32_t ms = self->Config.GetConnectTimeoutMs(self->Config.ConnectTimeoutContext);
    uint32_t boundedMs = (ms > SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS_MAX) ? SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS_MAX : ms;
    return (int) boundedMs;
}
