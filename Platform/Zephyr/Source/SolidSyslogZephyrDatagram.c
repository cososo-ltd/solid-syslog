/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrDatagram.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogUdpPayload.h"
#include "SolidSyslogZephyrAddressPrivate.h"
#include "SolidSyslogZephyrDatagramErrors.h"
#include "SolidSyslogZephyrDatagramPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrDatagramErrorSource = {
    "ZephyrDatagram",
    SolidSyslogDatagramErrors_Name
};

struct SolidSyslogAddress;

enum
{
    ZEPHYR_DATAGRAM_NO_SOCKET = -1
};

static bool ZephyrDatagram_Open(struct SolidSyslogDatagram* base);
static enum SolidSyslogDatagramSendResult ZephyrDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
);
static size_t ZephyrDatagram_MaxPayload(struct SolidSyslogDatagram* base);
static void ZephyrDatagram_Close(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogZephyrDatagram* ZephyrDatagram_SelfFromBase(struct SolidSyslogDatagram* base);
static inline bool ZephyrDatagram_IsSocketValid(int fd);
static inline void ZephyrDatagram_ConnectIfNeeded(
    struct SolidSyslogZephyrDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool ZephyrDatagram_IsRefusedForSize(int sendErrno);
static inline size_t ZephyrDatagram_StatedLimit(const struct SolidSyslogZephyrDatagram* self);
static inline size_t ZephyrDatagram_StackLimit(const struct SolidSyslogZephyrDatagram* self);

void SolidSyslogZephyrDatagram_Initialise(
    struct SolidSyslogDatagram* base,
    const struct SolidSyslogZephyrDatagramConfig* config
)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    self->Config.GetPayloadLimit = NULL;
    self->Config.PayloadLimitContext = NULL;
    if (config != NULL)
    {
        self->Config = *config;
    }
    self->Base.Open = ZephyrDatagram_Open;
    self->Base.SendTo = ZephyrDatagram_SendTo;
    self->Base.MaxPayload = ZephyrDatagram_MaxPayload;
    self->Base.Close = ZephyrDatagram_Close;
    self->Fd = ZEPHYR_DATAGRAM_NO_SOCKET;
    self->Connected = false;
}

static inline struct SolidSyslogZephyrDatagram* ZephyrDatagram_SelfFromBase(struct SolidSyslogDatagram* base)
{
    return (struct SolidSyslogZephyrDatagram*) base;
}

void SolidSyslogZephyrDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    ZephyrDatagram_Close(base);
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

static bool ZephyrDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    bool opened = false;
    if (ZephyrDatagram_IsSocketValid(self->Fd))
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        ZephyrDatagram_Report(
            SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_ARGUMENT,
            SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
        );
    }
    else
    {
        self->Fd = zsock_socket(NET_AF_INET, NET_SOCK_DGRAM, NET_IPPROTO_UDP);
        opened = ZephyrDatagram_IsSocketValid(self->Fd);
    }
    return opened;
}

static inline bool ZephyrDatagram_IsSocketValid(int fd)
{
    return fd >= 0;
}

static enum SolidSyslogDatagramSendResult ZephyrDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    ZephyrDatagram_ConnectIfNeeded(self, addr);
    ssize_t sent = zsock_sendto(
        self->Fd,
        buffer,
        size,
        ZSOCK_MSG_DONTWAIT,
        SolidSyslogZephyrAddress_AsConstSockaddr(addr),
        SolidSyslogZephyrAddress_Length(addr)
    );
    /* Read at once: MISRA 22.10 allows no library call between the function
     * that sets errno and the test of it. */
    int sendErrno = (sent < 0) ? errno : 0;
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT;
    if (sent < 0)
    {
        result = ZephyrDatagram_IsRefusedForSize(sendErrno) ? SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE
                                                            : SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    }
    return result;
}

static inline void ZephyrDatagram_ConnectIfNeeded(
    struct SolidSyslogZephyrDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (!self->Connected)
    {
        int rc = zsock_connect(
            self->Fd,
            SolidSyslogZephyrAddress_AsConstSockaddr(addr),
            SolidSyslogZephyrAddress_Length(addr)
        );
        self->Connected = (rc == 0);
    }
}

/* ENOMEM is the stack's answer for a datagram longer than the interface
 * carries; EMSGSIZE is the same on a socket set not to fragment. */
static inline bool ZephyrDatagram_IsRefusedForSize(int sendErrno)
{
    return (sendErrno == EMSGSIZE) || (sendErrno == ENOMEM);
}

static size_t ZephyrDatagram_MaxPayload(struct SolidSyslogDatagram* base)
{
    const struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    size_t result = ZephyrDatagram_StatedLimit(self);
    if (result == 0U)
    {
        result = ZephyrDatagram_StackLimit(self);
    }
    if (result == 0U)
    {
        result = SolidSyslogUdpPayload_Stated(NULL, NULL);
    }
    return result;
}

/* Zero where the config states no limit. */
static inline size_t ZephyrDatagram_StatedLimit(const struct SolidSyslogZephyrDatagram* self)
{
    size_t result = 0U;
    if (self->Config.GetPayloadLimit != NULL)
    {
        result = self->Config.GetPayloadLimit(self->Config.PayloadLimitContext);
    }
    return result;
}

/* Zero where the stack gives no answer. */
static inline size_t ZephyrDatagram_StackLimit(const struct SolidSyslogZephyrDatagram* self)
{
    size_t result = 0U;
    if (self->Connected)
    {
        int mtu = 0;
        net_socklen_t mtuSize = (net_socklen_t) sizeof(mtu);
        int rc = zsock_getsockopt(self->Fd, NET_IPPROTO_IP, ZSOCK_IP_MTU, &mtu, &mtuSize);
        if ((rc == 0) && (mtu > 0))
        {
            result = SolidSyslogUdpPayload_FromMtu((size_t) mtu, false);
        }
    }
    return result;
}

static void ZephyrDatagram_Close(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    if (ZephyrDatagram_IsSocketValid(self->Fd))
    {
        (void) zsock_close(self->Fd);
        self->Fd = ZEPHYR_DATAGRAM_NO_SOCKET;
        self->Connected = false;
    }
}
