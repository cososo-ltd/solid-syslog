/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLogger.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include "SolidSyslogCircularBuffer.h"
#include "SolidSyslogCaptureState.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogDiscardPolicy.h"
#include "SolidSyslogEndpoint.h"
#include "SolidSyslogEndpointHost.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogMetaSd.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogUdpSender.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAtomicCounter.h"
#include "SolidSyslogZephyrClock.h"
#include "SolidSyslogZephyrDatagram.h"
#include "SolidSyslogZephyrHostname.h"
#include "SolidSyslogZephyrLoggerPrivate.h"
#include "SolidSyslogZephyrMutex.h"
#include "SolidSyslogZephyrResolver.h"
#include "SolidSyslogZephyrSysUpTime.h"

/* An element the build leaves out is a NULL here, which the logger skips. */
enum
{
    ZEPHYR_LOGGER_SD_META,
    ZEPHYR_LOGGER_SD_TIME_QUALITY,
    ZEPHYR_LOGGER_SD_ORIGIN,
    ZEPHYR_LOGGER_SD_COUNT
};

static int ZephyrLogger_Init(void);
static enum SolidSyslogDiscardPolicy ZephyrLogger_GetDiscardPolicy(void* context);
static enum SolidSyslogCaptureState ZephyrLogger_GetCaptureState(void* context);
static void ZephyrLogger_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context);
static uint32_t ZephyrLogger_GetEndpointVersion(void* context);
static bool ZephyrLogger_IsDestinationKnown(void* context);
static void ZephyrLogger_GetAppName(struct SolidSyslogHeaderField* field, void* context);

static uint8_t ZephyrLogger_Ring[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_BUFFER_MESSAGES)];
static struct SolidSyslogMutex* ZephyrLogger_Mutex;
static struct SolidSyslogBuffer* ZephyrLogger_Buffer;
static struct SolidSyslogResolver* ZephyrLogger_Resolver;
static struct SolidSyslogAddress* ZephyrLogger_Address;
static struct SolidSyslogDatagram* ZephyrLogger_Datagram;
static struct SolidSyslogSender* ZephyrLogger_Sender;
static struct SolidSyslogAtomicCounter* ZephyrLogger_Counter;
static struct SolidSyslogStructuredData* ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_COUNT];
static struct SolidSyslog* ZephyrLogger_Instance;
static struct k_mutex ZephyrLogger_HostLock;
static char ZephyrLogger_Host[SOLIDSYSLOG_MAX_HOST_SIZE] = CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_HOST;
static atomic_t ZephyrLogger_HostVersion = ATOMIC_INIT(0);
static atomic_t ZephyrLogger_CaptureState = ATOMIC_INIT(SOLIDSYSLOG_CAPTURE_ON);

struct SolidSyslog* SolidSyslogZephyrLogger_Get(void)
{
    return ZephyrLogger_Instance;
}

void SolidSyslogZephyrLogger_SetHost(const char* host)
{
    (void) k_mutex_lock(&ZephyrLogger_HostLock, K_FOREVER);
    size_t length = 0U;
    while ((length < (sizeof(ZephyrLogger_Host) - 1U)) && (host[length] != '\0'))
    {
        ZephyrLogger_Host[length] = host[length];
        length++;
    }
    ZephyrLogger_Host[length] = '\0';
    (void) atomic_set(&ZephyrLogger_HostVersion, atomic_get(&ZephyrLogger_HostVersion) + 1);
    (void) k_mutex_unlock(&ZephyrLogger_HostLock);
}

void SolidSyslogZephyrLogger_SetCaptureState(enum SolidSyslogCaptureState state)
{
    (void) atomic_set(&ZephyrLogger_CaptureState, (atomic_val_t) state);
}

static int ZephyrLogger_Init(void)
{
    (void) k_mutex_init(&ZephyrLogger_HostLock);
    ZephyrLogger_Mutex = SolidSyslogZephyrMutex_Create();
    ZephyrLogger_Buffer = SolidSyslogCircularBuffer_Create(
        ZephyrLogger_Mutex,
        ZephyrLogger_Ring,
        sizeof(ZephyrLogger_Ring),
        ZephyrLogger_GetDiscardPolicy,
        NULL
    );
    ZephyrLogger_Resolver = SolidSyslogZephyrResolver_Create();
    ZephyrLogger_Address = SolidSyslogZephyrAddress_Create();
    ZephyrLogger_Datagram = SolidSyslogZephyrDatagram_Create(NULL);
    const struct SolidSyslogUdpSenderConfig senderConfig = {
        .Resolver = ZephyrLogger_Resolver,
        .Datagram = ZephyrLogger_Datagram,
        .Address = ZephyrLogger_Address,
        .Endpoint = ZephyrLogger_GetEndpoint,
        .EndpointVersion = ZephyrLogger_GetEndpointVersion,
    };
    ZephyrLogger_Sender = SolidSyslogUdpSender_Create(&senderConfig);
    ZephyrLogger_Counter = SolidSyslogZephyrAtomicCounter_Create();
    const struct SolidSyslogMetaSdConfig metaConfig = {
        .Counter = ZephyrLogger_Counter,
        .GetSysUpTime = SolidSyslogZephyr_GetSysUpTime,
    };
    ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_META] = SolidSyslogMetaSd_Create(&metaConfig);
    ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_TIME_QUALITY] = SolidSyslogZephyrLoggerTimeQuality_Create();
    ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_ORIGIN] = SolidSyslogZephyrLoggerOrigin_Create();
    const struct SolidSyslogConfig config = {
        .Buffer = ZephyrLogger_Buffer,
        .Sender = ZephyrLogger_Sender,
        .Clock = SolidSyslogZephyr_GetTimestamp,
        .GetHostname = SolidSyslogZephyr_GetHostname,
        .GetAppName = ZephyrLogger_GetAppName,
        .Store = SolidSyslogNullStore_Get(),
        .Sd = ZephyrLogger_Sd,
        .SdCount = (size_t) ZEPHYR_LOGGER_SD_COUNT,
        .IsDestinationKnown = ZephyrLogger_IsDestinationKnown,
        .GetCaptureState = ZephyrLogger_GetCaptureState,
    };
    ZephyrLogger_Instance = SolidSyslog_Create(&config);
    return 0;
}

/* Kconfig numbers its choice in this order. */
static enum SolidSyslogDiscardPolicy ZephyrLogger_GetDiscardPolicy(void* context)
{
    static const enum SolidSyslogDiscardPolicy policies[] = {
        SOLIDSYSLOG_DISCARD_POLICY_OLDEST,
        SOLIDSYSLOG_DISCARD_POLICY_NEWEST,
        SOLIDSYSLOG_DISCARD_POLICY_HALT,
    };
    (void) context;
    return policies[CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_DISCARD_POLICY];
}

static void ZephyrLogger_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    (void) context;
    (void) k_mutex_lock(&ZephyrLogger_HostLock, K_FOREVER);
    SolidSyslogEndpointHost_String(endpoint->Host, ZephyrLogger_Host, sizeof(ZephyrLogger_Host));
    (void) k_mutex_unlock(&ZephyrLogger_HostLock);
    endpoint->Port = (uint16_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_UDP_PORT;
}

static uint32_t ZephyrLogger_GetEndpointVersion(void* context)
{
    (void) context;
    return (uint32_t) atomic_get(&ZephyrLogger_HostVersion);
}

/* The first byte alone is read, which SetHost writes whole. */
static bool ZephyrLogger_IsDestinationKnown(void* context)
{
    (void) context;
    return ZephyrLogger_Host[0] != '\0';
}

static enum SolidSyslogCaptureState ZephyrLogger_GetCaptureState(void* context)
{
    (void) context;
    return (enum SolidSyslogCaptureState) atomic_get(&ZephyrLogger_CaptureState);
}

static void ZephyrLogger_GetAppName(struct SolidSyslogHeaderField* field, void* context)
{
    (void) context;
    SolidSyslogHeaderField_PrintUsAscii(
        field,
        CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_APP_NAME,
        sizeof(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_APP_NAME) - 1U
    );
}

SYS_INIT(ZephyrLogger_Init, APPLICATION, 90);
