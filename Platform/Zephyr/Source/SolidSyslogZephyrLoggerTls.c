/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLoggerPrivate.h"

#if defined(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS)

#include <zephyr/net/tls_credentials.h>

#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogEndpoint.h"
#include "SolidSyslogStreamSender.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrStream.h"

static void ZephyrLoggerTls_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context);

static const sec_tag_t ZephyrLoggerTls_Tags[] = {1};

static struct SolidSyslogAddress* ZephyrLoggerTls_Address;
static struct SolidSyslogStream* ZephyrLoggerTls_Stream;
static struct SolidSyslogSender* ZephyrLoggerTls_Sender;

struct SolidSyslogSender* SolidSyslogZephyrLoggerTls_Create(struct SolidSyslogResolver* resolver)
{
    const struct SolidSyslogZephyrStreamTls tls = {
        .SecurityTags = ZephyrLoggerTls_Tags,
        .SecurityTagCount = 1U,
    };
    const struct SolidSyslogZephyrStreamConfig streamConfig = {.Tls = &tls};
    ZephyrLoggerTls_Address = SolidSyslogZephyrAddress_Create();
    ZephyrLoggerTls_Stream = SolidSyslogZephyrStream_Create(&streamConfig);
    const struct SolidSyslogStreamSenderConfig config = {
        .Resolver = resolver,
        .Stream = ZephyrLoggerTls_Stream,
        .Address = ZephyrLoggerTls_Address,
        .Endpoint = ZephyrLoggerTls_GetEndpoint,
        .EndpointVersion = SolidSyslogZephyrLogger_GetHostVersion,
    };
    ZephyrLoggerTls_Sender = SolidSyslogStreamSender_Create(&config);
    return ZephyrLoggerTls_Sender;
}

void SolidSyslogZephyrLoggerTls_Destroy(void)
{
    SolidSyslogStreamSender_Destroy(ZephyrLoggerTls_Sender);
    SolidSyslogZephyrStream_Destroy(ZephyrLoggerTls_Stream);
    SolidSyslogZephyrAddress_Destroy(ZephyrLoggerTls_Address);
}

static void ZephyrLoggerTls_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    (void) context;
    SolidSyslogZephyrLogger_WriteHost(endpoint->Host);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS */
