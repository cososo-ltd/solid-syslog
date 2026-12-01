/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrDatagram.h"

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/net/net_ip.h>
#include <zephyr/net/socket.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogNullDatagram.h"
#include "SolidSyslogZephyrDatagramErrors.h"
#include "SolidSyslogZephyrDatagramPrivate.h"

const struct SolidSyslogErrorSource SolidSyslogZephyrDatagramErrorSource = {
    "ZephyrDatagram",
    SolidSyslogDatagramErrors_Name
};

static bool ZephyrDatagram_Open(struct SolidSyslogDatagram* base);

static inline struct SolidSyslogZephyrDatagram* ZephyrDatagram_SelfFromBase(struct SolidSyslogDatagram* base);

void SolidSyslogZephyrDatagram_Initialise(
    struct SolidSyslogDatagram* base,
    const struct SolidSyslogZephyrDatagramConfig* config
)
{
    (void) config;
    *base = *SolidSyslogNullDatagram_Get();
    base->Open = ZephyrDatagram_Open;
}

void SolidSyslogZephyrDatagram_Cleanup(struct SolidSyslogDatagram* base)
{
    /* Overwrite the abstract base with the shared NullDatagram vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullDatagram_Get();
}

static bool ZephyrDatagram_Open(struct SolidSyslogDatagram* base)
{
    struct SolidSyslogZephyrDatagram* self = ZephyrDatagram_SelfFromBase(base);
    self->Fd = zsock_socket(NET_AF_INET, NET_SOCK_DGRAM, NET_IPPROTO_UDP);
    return true;
}

static inline struct SolidSyslogZephyrDatagram* ZephyrDatagram_SelfFromBase(struct SolidSyslogDatagram* base)
{
    return (struct SolidSyslogZephyrDatagram*) base;
}
