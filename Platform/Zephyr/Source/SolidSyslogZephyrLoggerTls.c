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
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrStream.h"

static void ZephyrLoggerTls_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context);

static struct SolidSyslogAddress* ZephyrLoggerTls_Address;
static struct SolidSyslogStream* ZephyrLoggerTls_Stream;
static struct SolidSyslogSender* ZephyrLoggerTls_Sender;

struct SolidSyslogSender* SolidSyslogZephyrLoggerTls_Create(struct SolidSyslogResolver* resolver)
{
    /* Kept: the stream borrows them. The client's tag is last, so that a
     * build with none passes the first alone. */
    static const sec_tag_t tags[] = {
        (sec_tag_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_TRUST_TAG,
        (sec_tag_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_CLIENT_TAG,
    };
    const struct SolidSyslogZephyrStreamTls tls = {
        .SecurityTags = tags,
        .SecurityTagCount = (size_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_TAG_COUNT,
        .PeerHostname = SolidSyslogZephyrLogger_GetTlsPeerName(),
        .VerifyPeerName = (CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_PEER_NAME_CHECK != 0),
    };
    const struct SolidSyslogZephyrStreamConfig streamConfig = {.Tls = &tls};
    ZephyrLoggerTls_Address = SolidSyslogZephyrAddress_Create();
    ZephyrLoggerTls_Stream = SolidSyslogZephyrStream_Create(&streamConfig);
    const struct SolidSyslogStreamSenderConfig config = {
        .Resolver = resolver,
        .Stream = ZephyrLoggerTls_Stream,
        .Address = ZephyrLoggerTls_Address,
        .Endpoint = ZephyrLoggerTls_GetEndpoint,
        .EndpointVersion = SolidSyslogZephyrLogger_GetEndpointVersion,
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

const char* SolidSyslogZephyrLoggerTls_GetKconfigPeerName(void)
{
    return CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_PEER_NAME;
}

static void ZephyrLoggerTls_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    (void) context;
    SolidSyslogZephyrLogger_WriteEndpoint(endpoint, (uint16_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_PORT);
}

#endif /* CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS */
