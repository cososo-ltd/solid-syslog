/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_UDP)

#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogEndpoint.h"
#include "SolidSyslogUdpSender.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrDatagram.h"

static void ZephyrLoggerUdp_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context);

static struct SolidSyslogAddress* ZephyrLoggerUdp_Address;
static struct SolidSyslogDatagram* ZephyrLoggerUdp_Datagram;
static struct SolidSyslogSender* ZephyrLoggerUdp_Sender;

struct SolidSyslogSender* SolidSyslogZephyrLoggerUdp_Create(struct SolidSyslogResolver* resolver)
{
    ZephyrLoggerUdp_Address = SolidSyslogZephyrAddress_Create();
    ZephyrLoggerUdp_Datagram = SolidSyslogZephyrDatagram_Create(NULL);
    const struct SolidSyslogUdpSenderConfig config = {
        .Resolver = resolver,
        .Datagram = ZephyrLoggerUdp_Datagram,
        .Address = ZephyrLoggerUdp_Address,
        .Endpoint = ZephyrLoggerUdp_GetEndpoint,
        .EndpointVersion = SolidSyslogZephyrLogger_GetHostVersion,
    };
    ZephyrLoggerUdp_Sender = SolidSyslogUdpSender_Create(&config);
    return ZephyrLoggerUdp_Sender;
}

void SolidSyslogZephyrLoggerUdp_Destroy(void)
{
    SolidSyslogUdpSender_Destroy(ZephyrLoggerUdp_Sender);
    SolidSyslogZephyrDatagram_Destroy(ZephyrLoggerUdp_Datagram);
    SolidSyslogZephyrAddress_Destroy(ZephyrLoggerUdp_Address);
}

static void ZephyrLoggerUdp_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    (void) context;
    SolidSyslogZephyrLogger_WriteHost(endpoint->Host);
    endpoint->Port = (uint16_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_UDP_PORT;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_UDP */
