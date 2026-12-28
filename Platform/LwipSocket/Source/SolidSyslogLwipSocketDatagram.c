/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "lwip/opt.h"

#if LWIP_SOCKET && LWIP_UDP

#include "lwip/errno.h"
#include "lwip/sockets.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogLwipSocketAddressPrivate.h"
#include "SolidSyslogLwipSocketDatagramErrors.h"
#include "SolidSyslogLwipSocketDatagramPrivate.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogUdpPayload.h"

const struct SolidSyslogErrorSource SolidSyslogLwipSocketDatagramErrorSource = {
    "LwipSocketDatagram",
    SolidSyslogDatagramErrors_Name
};

struct SolidSyslogAddress;

enum
{
    INVALID_SOCKET = -1
};

static bool LwipSocketDatagram_Open(struct SolidSyslogDatagram* base);
static enum SolidSyslogDatagramSendResult LwipSocketDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
);
static size_t LwipSocketDatagram_MaxPayload(struct SolidSyslogDatagram* base);
static void LwipSocketDatagram_Close(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogLwipSocketDatagram* LwipSocketDatagram_SelfFromBase(struct SolidSyslogDatagram* base);
static inline bool LwipSocketDatagram_IsSocketValid(int fd);

void SolidSyslogLwipSocketDatagram_Initialise(
    struct SolidSyslogDatagram* base,
    const struct SolidSyslogLwipSocketDatagramConfig* config
)
{
    struct SolidSyslogLwipSocketDatagram* self = LwipSocketDatagram_SelfFromBase(base);
    self->Config.GetPayloadLimit = NULL;
    self->Config.PayloadLimitContext = NULL;
    if (config != NULL)
    {
        self->Config = *config;
    }
    self->Base.Open = LwipSocketDatagram_Open;
    self->Base.SendTo = LwipSocketDatagram_SendTo;
    self->Base.MaxPayload = LwipSocketDatagram_MaxPayload;
    self->Base.Close = LwipSocketDatagram_Close;
    self->Fd = INVALID_SOCKET;
}

void SolidSyslogLwipSocketDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    LwipSocketDatagram_Close(base);
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

static bool LwipSocketDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogLwipSocketDatagram* self = LwipSocketDatagram_SelfFromBase(base);
    bool opened = false;
    if (LwipSocketDatagram_IsSocketValid(self->Fd))
    {
        /* Refused by contract, not reconnected: what is held stays as it is. */
        LwipSocketDatagram_Report(
            SOLIDSYSLOG_BAD_ARGUMENT_SEVERITY,
            SOLIDSYSLOG_CAT_BAD_ARGUMENT,
            SOLIDSYSLOG_DATAGRAM_ERROR_ALREADY_OPEN
        );
    }
    else
    {
        self->Fd = lwip_socket(AF_INET, SOCK_DGRAM, 0);
        opened = LwipSocketDatagram_IsSocketValid(self->Fd);
    }
    return opened;
}

static inline bool LwipSocketDatagram_IsSocketValid(int fd)
{
    return fd >= 0;
}

static inline struct SolidSyslogLwipSocketDatagram* LwipSocketDatagram_SelfFromBase(struct SolidSyslogDatagram* base)
{
    return (struct SolidSyslogLwipSocketDatagram*) base;
}

static enum SolidSyslogDatagramSendResult LwipSocketDatagram_SendTo(
    struct SolidSyslogDatagram* base,
    const void* buffer,
    size_t size,
    const struct SolidSyslogAddress* addr
)
{
    struct SolidSyslogLwipSocketDatagram* self = LwipSocketDatagram_SelfFromBase(base);
    ssize_t sent = lwip_sendto(
        self->Fd,
        buffer,
        size,
        0,
        SolidSyslogLwipSocketAddress_AsConstSockaddr(addr),
        (socklen_t) sizeof(struct sockaddr_in)
    );
    /* Captured immediately after lwip_sendto so the test below satisfies
     * MISRA 22.10 - no intervening library call between the errno-setting
     * function and the read. */
    int sendErrno = (sent < 0) ? errno : 0;
    enum SolidSyslogDatagramSendResult result = SOLIDSYSLOG_DATAGRAM_SEND_RESULT_SENT;

    if (sent < 0)
    {
        result = (sendErrno == EMSGSIZE) ? SOLIDSYSLOG_DATAGRAM_SEND_RESULT_OVERSIZE
                                         : SOLIDSYSLOG_DATAGRAM_SEND_RESULT_FAILED;
    }
    return result;
}

/* lwIP's sockets layer exposes no IP_MTU, so the path MTU cannot be read back
 * and the integrator's stated limit is the only honest answer. */
static size_t LwipSocketDatagram_MaxPayload(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogLwipSocketDatagram* self = LwipSocketDatagram_SelfFromBase(base);
    return SolidSyslogUdpPayload_Stated(self->Config.GetPayloadLimit, self->Config.PayloadLimitContext);
}

static void LwipSocketDatagram_Close(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogLwipSocketDatagram* self = LwipSocketDatagram_SelfFromBase(base);
    if (LwipSocketDatagram_IsSocketValid(self->Fd))
    {
        (void) lwip_close(self->Fd);
        self->Fd = INVALID_SOCKET;
    }
}

#else

/* ISO C forbids an empty translation unit. */
typedef int LwipSocketDatagram_EmptyTranslationUnit;

#endif /* LWIP_SOCKET && LWIP_UDP */
