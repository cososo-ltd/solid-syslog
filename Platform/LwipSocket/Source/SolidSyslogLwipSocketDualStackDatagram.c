/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "lwip/opt.h"

/* An IPv6 destination needs a type the stack has only when built for IPv6. */
#if LWIP_SOCKET && LWIP_UDP && LWIP_IPV6

#include "lwip/errno.h"
#include "lwip/sockets.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipSocketAddressPrivate.h"
#include "SolidSyslogLwipSocketDualStackDatagramErrors.h"
#include "SolidSyslogLwipSocketDualStackDatagramPrivate.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogUdpPayload.h"

const struct SolidSyslogErrorSource SolidSyslogLwipSocketDualStackDatagramErrorSource = {
    "LwipSocketDualStackDatagram",
    SolidSyslogDatagramErrors_Name
};

struct SolidSyslogAddress;

enum
{
    INVALID_SOCKET = -1
};

static bool LwipSocketDualStackDatagram_Open(struct SolidSyslogDatagram* base);
static enum SolidSyslogDatagramSendResult LwipSocketDualStackDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
);
static size_t LwipSocketDualStackDatagram_MaxPayload(struct SolidSyslogDatagram* base);
static void LwipSocketDualStackDatagram_Close(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogLwipSocketDualStackDatagram* LwipSocketDualStackDatagram_SelfFromBase(
    struct SolidSyslogDatagram* base
);
static inline bool LwipSocketDualStackDatagram_TakeSocketIfNeeded(
    struct SolidSyslogLwipSocketDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
);
static inline bool LwipSocketDualStackDatagram_IsSocketValid(int fd);
static inline size_t LwipSocketDualStackDatagram_StatedIpv6Limit(
    const struct SolidSyslogLwipSocketDualStackDatagram* self
);

void SolidSyslogLwipSocketDualStackDatagram_Initialise(
    struct SolidSyslogDatagram* base,
    const struct SolidSyslogLwipSocketDualStackDatagramConfig* config
)
{
    struct SolidSyslogLwipSocketDualStackDatagram* self = LwipSocketDualStackDatagram_SelfFromBase(base);
    self->Config.GetIpv4PayloadLimit = NULL;
    self->Config.Ipv4PayloadLimitContext = NULL;
    self->Config.GetIpv6PayloadLimit = NULL;
    self->Config.Ipv6PayloadLimitContext = NULL;
    if (config != NULL)
    {
        self->Config = *config;
    }
    self->Base.Open = LwipSocketDualStackDatagram_Open;
    self->Base.SendTo = LwipSocketDualStackDatagram_SendTo;
    self->Base.MaxPayload = LwipSocketDualStackDatagram_MaxPayload;
    self->Base.Close = LwipSocketDualStackDatagram_Close;
    self->Fd = INVALID_SOCKET;
    self->IsOpen = false;
    self->IsIpv6 = false;
}

static inline struct SolidSyslogLwipSocketDualStackDatagram* LwipSocketDualStackDatagram_SelfFromBase(
    struct SolidSyslogDatagram* base
)
{
    return (struct SolidSyslogLwipSocketDualStackDatagram*) base;
}

void SolidSyslogLwipSocketDualStackDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    LwipSocketDualStackDatagram_Close(base);
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

/* No socket is taken here. The sender opens its datagram before it resolves
 * its destination, so the family the socket must be is not yet known. */
static bool LwipSocketDualStackDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogLwipSocketDualStackDatagram* self = LwipSocketDualStackDatagram_SelfFromBase(base);
    bool opened = false;
    if (self->IsOpen)
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        LwipSocketDualStackDatagram_Report(
            SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_ARGUMENT,
            SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
        );
    }
    else
    {
        self->IsOpen = true;
        opened = true;
    }
    return opened;
}

static enum SolidSyslogDatagramSendResult LwipSocketDualStackDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
)
{
    struct SolidSyslogLwipSocketDualStackDatagram* self = LwipSocketDualStackDatagram_SelfFromBase(base);
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    if (LwipSocketDualStackDatagram_TakeSocketIfNeeded(self, addr))
    {
        ssize_t sent = lwip_sendto(
            self->Fd,
            buffer,
            size,
            0,
            SolidSyslogLwipSocketAddress_AsConstSockaddr(addr),
            SolidSyslogLwipSocketAddress_Length(addr)
        );
        /* Captured immediately after lwip_sendto so the test below satisfies
         * MISRA 22.10 - no intervening library call between the errno-setting
         * function and the read. */
        int sendErrno = (sent < 0) ? errno : 0;
        if (sent >= 0)
        {
            result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT;
        }
        else if (sendErrno == EMSGSIZE)
        {
            result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE;
        }
        else
        {
            /* generic send failure - result stays Failed */
        }
    }
    return result;
}

/* The first SendTo is the first call to see the destination, and so its
 * family. A socket that could not be taken is tried for again on the next. */
static inline bool LwipSocketDualStackDatagram_TakeSocketIfNeeded(
    struct SolidSyslogLwipSocketDualStackDatagram* self,
    const struct SolidSyslogAddress* addr
)
{
    if (self->IsOpen && !LwipSocketDualStackDatagram_IsSocketValid(self->Fd))
    {
        self->IsIpv6 = SolidSyslogLwipSocketAddress_IsIpv6(addr);
        self->Fd = lwip_socket(SolidSyslogLwipSocketAddress_Family(addr), SOCK_DGRAM, 0);
    }
    return LwipSocketDualStackDatagram_IsSocketValid(self->Fd);
}

static inline bool LwipSocketDualStackDatagram_IsSocketValid(int fd)
{
    return fd >= 0;
}

/* lwIP's sockets layer exposes no path MTU for either family, so the limit
 * the integrator states for the family being sent to is the only honest
 * answer. Before a send has shown the family it is the IPv4 one. */
static size_t LwipSocketDualStackDatagram_MaxPayload(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogLwipSocketDualStackDatagram* self = LwipSocketDualStackDatagram_SelfFromBase(base);
    return self->IsIpv6 ? LwipSocketDualStackDatagram_StatedIpv6Limit(self)
                        : SolidSyslogUdpPayload_Stated(
                              self->Config.GetIpv4PayloadLimit,
                              self->Config.Ipv4PayloadLimitContext
                          );
}

static inline size_t LwipSocketDualStackDatagram_StatedIpv6Limit(
    const struct SolidSyslogLwipSocketDualStackDatagram* self
)
{
    size_t stated = 0U;
    if (self->Config.GetIpv6PayloadLimit != NULL)
    {
        stated = self->Config.GetIpv6PayloadLimit(self->Config.Ipv6PayloadLimitContext);
    }
    return (stated > 0U) ? stated : SolidSyslogUdpPayload_UnknownPath(true);
}

static void LwipSocketDualStackDatagram_Close(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogLwipSocketDualStackDatagram* self = LwipSocketDualStackDatagram_SelfFromBase(base);
    if (LwipSocketDualStackDatagram_IsSocketValid(self->Fd))
    {
        (void) lwip_close(self->Fd);
        self->Fd = INVALID_SOCKET;
    }
    self->IsOpen = false;
    self->IsIpv6 = false;
}

#else

/* ISO C forbids an empty translation unit. */
typedef int LwipSocketDualStackDatagram_EmptyTranslationUnit;

#endif /* LWIP_SOCKET && LWIP_UDP && LWIP_IPV6 */
