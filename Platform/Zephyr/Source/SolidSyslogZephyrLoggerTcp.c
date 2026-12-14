/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogEndpoint.h"
#include "SolidSyslogStreamSender.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrStream.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TCP)

static void ZephyrLoggerTcp_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context);

static struct SolidSyslogAddress* ZephyrLoggerTcp_Address;
static struct SolidSyslogStream* ZephyrLoggerTcp_Stream;
static struct SolidSyslogSender* ZephyrLoggerTcp_Sender;

struct SolidSyslogSender* SolidSyslogZephyrLoggerTcp_Create(struct SolidSyslogResolver* resolver)
{
    ZephyrLoggerTcp_Address = SolidSyslogZephyrAddress_Create();
    ZephyrLoggerTcp_Stream = SolidSyslogZephyrStream_Create(NULL);
    const struct SolidSyslogStreamSenderConfig config = {
        .Resolver = resolver,
        .Stream = ZephyrLoggerTcp_Stream,
        .Address = ZephyrLoggerTcp_Address,
        .Endpoint = ZephyrLoggerTcp_GetEndpoint,
        .EndpointVersion = SolidSyslogZephyrLogger_GetHostVersion,
    };
    ZephyrLoggerTcp_Sender = SolidSyslogStreamSender_Create(&config);
    return ZephyrLoggerTcp_Sender;
}

void SolidSyslogZephyrLoggerTcp_Destroy(void)
{
    SolidSyslogStreamSender_Destroy(ZephyrLoggerTcp_Sender);
    SolidSyslogZephyrStream_Destroy(ZephyrLoggerTcp_Stream);
    SolidSyslogZephyrAddress_Destroy(ZephyrLoggerTcp_Address);
}

static void ZephyrLoggerTcp_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    (void) context;
    SolidSyslogZephyrLogger_WriteHost(endpoint->Host);
    endpoint->Port = (uint16_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TCP_PORT;
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TCP */
