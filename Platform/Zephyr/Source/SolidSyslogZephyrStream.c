/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrStream.h"

#include <errno.h>
#include <stdbool.h>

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

static bool ZephyrStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr);

void SolidSyslogZephyrStream_Initialise(
    struct SolidSyslogStream* base,
    const struct SolidSyslogZephyrStreamConfig* config
)
{
    (void) config;
    *base = *SolidSyslogNullStream_Get();
    base->Open = ZephyrStream_Open;
}

void SolidSyslogZephyrStream_Cleanup(struct SolidSyslogStream* base)
{
    /* Overwrite the abstract base with the shared NullStream vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullStream_Get();
}

static bool ZephyrStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr)
{
    (void) base;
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
        (void) zsock_poll(&waited, 1, (int) SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS);
    }
    return true;
}
