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
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogEndpointHost.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogMetaSd.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogSwitchingSender.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrAtomicCounter.h"
#include "SolidSyslogZephyrClock.h"
#include "SolidSyslogZephyrHostname.h"
#include "SolidSyslogZephyrLoggerErrors.h"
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

enum
{
    ZEPHYR_LOGGER_NO_SENDER = UINT8_MAX
};

typedef struct SolidSyslogSender* (*SolidSyslogZephyrLoggerSenderCreateFunction)(struct SolidSyslogResolver* resolver);

static inline void ZephyrLogger_KeepHost(const char* host);
static inline void ZephyrLogger_CopyHost(char* destination, const char* source);
static inline bool ZephyrLogger_IsBuilt(enum SolidSyslogZephyrLoggerTransport transport);
static inline void ZephyrLogger_ReportBadConfig(enum SolidSyslogZephyrLoggerErrors code);
static int ZephyrLogger_Init(void);
static inline struct SolidSyslogSender* ZephyrLogger_CreateSender(void);
static uint8_t ZephyrLogger_SelectSender(void* context);
static enum SolidSyslogCaptureState ZephyrLogger_GetCaptureState(void* context);
static bool ZephyrLogger_IsDestinationKnown(void* context);

static struct SolidSyslogMutex* ZephyrLogger_Mutex;
static struct SolidSyslogBuffer* ZephyrLogger_RingBuffer;
static struct SolidSyslogBuffer* ZephyrLogger_Buffer;
static struct SolidSyslogResolver* ZephyrLogger_Resolver;
/* How many senders the build holds, and where each transport's is among them. */
static size_t ZephyrLogger_SenderCount;
static uint8_t ZephyrLogger_SenderOf[SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX];
static atomic_t ZephyrLogger_SelectedSender = ATOMIC_INIT(0);
static struct SolidSyslogSender* ZephyrLogger_Sender;
static struct SolidSyslogAtomicCounter* ZephyrLogger_Counter;
static struct SolidSyslogStructuredData* ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_COUNT];
static struct SolidSyslog* ZephyrLogger_Instance;
static struct k_mutex ZephyrLogger_HostLock;
static char ZephyrLogger_Host[SOLIDSYSLOG_MAX_HOST_SIZE];
static atomic_t ZephyrLogger_HostVersion = ATOMIC_INIT(0);
const struct SolidSyslogErrorSource SolidSyslogZephyrLoggerErrorSource = {
    "ZephyrLogger",
    SolidSyslogZephyrLoggerErrors_Name
};

static atomic_t ZephyrLogger_CaptureState = ATOMIC_INIT(SOLIDSYSLOG_CAPTURE_ON);

struct SolidSyslog* SolidSyslogZephyrLogger_Get(void)
{
    return ZephyrLogger_Instance;
}

void SolidSyslogZephyrLogger_Destroy(void)
{
    SolidSyslogZephyrLoggerThread_Stop();
    SolidSyslogZephyrLoggerChannel_Destroy();
    SolidSyslog_Destroy(ZephyrLogger_Instance);
    ZephyrLogger_Instance = NULL;
    SolidSyslogZephyrLoggerStore_Destroy();
    SolidSyslogZephyrLoggerScratch_Destroy();
    SolidSyslogMetaSd_Destroy(ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_META]);
    SolidSyslogZephyrLoggerTimeQuality_Destroy(ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_TIME_QUALITY]);
    SolidSyslogZephyrLoggerOrigin_Destroy(ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_ORIGIN]);
    SolidSyslogZephyrAtomicCounter_Destroy(ZephyrLogger_Counter);
    if (ZephyrLogger_SenderCount > 1U)
    {
        SolidSyslogSwitchingSender_Destroy(ZephyrLogger_Sender);
    }
    SolidSyslogZephyrLoggerTls_Destroy();
    SolidSyslogZephyrLoggerTcp_Destroy();
    SolidSyslogZephyrLoggerUdp_Destroy();
    SolidSyslogZephyrResolver_Destroy(ZephyrLogger_Resolver);
    SolidSyslogZephyrLoggerThread_UnwrapBuffer(ZephyrLogger_Buffer);
    SolidSyslogCircularBuffer_Destroy(ZephyrLogger_RingBuffer);
    SolidSyslogZephyrMutex_Destroy(ZephyrLogger_Mutex);
}

void SolidSyslogZephyrLogger_SetHost(const char* host)
{
    ZephyrLogger_KeepHost(host);
    SolidSyslogZephyrLoggerThread_Wake();
}

static inline void ZephyrLogger_KeepHost(const char* host)
{
    (void) k_mutex_lock(&ZephyrLogger_HostLock, K_FOREVER);
    ZephyrLogger_CopyHost(ZephyrLogger_Host, host);
    (void) atomic_set(&ZephyrLogger_HostVersion, atomic_get(&ZephyrLogger_HostVersion) + 1);
    (void) k_mutex_unlock(&ZephyrLogger_HostLock);
}

static inline void ZephyrLogger_CopyHost(char* destination, const char* source)
{
    size_t length = 0U;
    while ((length < ((size_t) SOLIDSYSLOG_MAX_HOST_SIZE - 1U)) && (source[length] != '\0'))
    {
        destination[length] = source[length];
        length++;
    }
    destination[length] = '\0';
}

void SolidSyslogZephyrLogger_WriteHost(struct SolidSyslogEndpointHost* host)
{
    (void) k_mutex_lock(&ZephyrLogger_HostLock, K_FOREVER);
    SolidSyslogEndpointHost_String(host, ZephyrLogger_Host, sizeof(ZephyrLogger_Host));
    (void) k_mutex_unlock(&ZephyrLogger_HostLock);
}

void SolidSyslogZephyrLogger_WriteHostAndName(struct SolidSyslogEndpointHost* host, char* name)
{
    (void) k_mutex_lock(&ZephyrLogger_HostLock, K_FOREVER);
    SolidSyslogEndpointHost_String(host, ZephyrLogger_Host, sizeof(ZephyrLogger_Host));
    ZephyrLogger_CopyHost(name, ZephyrLogger_Host);
    (void) k_mutex_unlock(&ZephyrLogger_HostLock);
}

uint32_t SolidSyslogZephyrLogger_GetHostVersion(void* context)
{
    (void) context;
    return (uint32_t) atomic_get(&ZephyrLogger_HostVersion);
}

void SolidSyslogZephyrLogger_SelectTransport(enum SolidSyslogZephyrLoggerTransport transport)
{
    if (ZephyrLogger_IsBuilt(transport) == true)
    {
        (void) atomic_set(&ZephyrLogger_SelectedSender, (atomic_val_t) ZephyrLogger_SenderOf[transport]);
        SolidSyslogZephyrLoggerThread_Wake();
    }
    else
    {
        ZephyrLogger_ReportBadConfig(SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT);
    }
}

static inline bool ZephyrLogger_IsBuilt(enum SolidSyslogZephyrLoggerTransport transport)
{
    return ZephyrLogger_SenderOf[transport] != ZEPHYR_LOGGER_NO_SENDER;
}

static inline void ZephyrLogger_ReportBadConfig(enum SolidSyslogZephyrLoggerErrors code)
{
    SolidSyslog_Error(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogZephyrLoggerErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        (int32_t) code
    );
}

void SolidSyslogZephyrLogger_SetCaptureState(enum SolidSyslogCaptureState state)
{
    (void) atomic_set(&ZephyrLogger_CaptureState, (atomic_val_t) state);
    SolidSyslogZephyrLoggerThread_Wake();
}

static int ZephyrLogger_Init(void)
{
    static uint8_t
        ring[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES((size_t) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_BUFFER_MESSAGES)];
    (void) k_mutex_init(&ZephyrLogger_HostLock);
    ZephyrLogger_KeepHost("");

    static const enum SolidSyslogCaptureState atBoot[] = {SOLIDSYSLOG_CAPTURE_ON, SOLIDSYSLOG_CAPTURE_UNDECIDED};

    (void) atomic_set(&ZephyrLogger_CaptureState, (atomic_val_t) atBoot[CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_BOOT_CAPTURE]);
    ZephyrLogger_Mutex = SolidSyslogZephyrMutex_Create();
    ZephyrLogger_RingBuffer = SolidSyslogCircularBuffer_Create(
        ZephyrLogger_Mutex,
        ring,
        sizeof(ring),
        SolidSyslogZephyrLogger_GetDiscardPolicy,
        NULL
    );
    ZephyrLogger_Buffer = SolidSyslogZephyrLoggerThread_WrapBuffer(ZephyrLogger_RingBuffer);
    ZephyrLogger_Resolver = SolidSyslogZephyrResolver_Create();
    ZephyrLogger_Sender = ZephyrLogger_CreateSender();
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
        .GetAppName = SolidSyslogZephyrLogger_WriteAppName,
        .Store = SolidSyslogZephyrLoggerStore_Create(),
        .Scratch = SolidSyslogZephyrLoggerScratch_Create(),
        .Sd = ZephyrLogger_Sd,
        .SdCount = (size_t) ZEPHYR_LOGGER_SD_COUNT,
        .GetDiscardPolicy = SolidSyslogZephyrLogger_GetDiscardPolicy,
        .IsDestinationKnown = ZephyrLogger_IsDestinationKnown,
        .GetCaptureState = ZephyrLogger_GetCaptureState,
        .IsStoreReady = SolidSyslogZephyrLoggerStore_IsReady,
    };
    ZephyrLogger_Instance = SolidSyslog_Create(&config);
    SolidSyslogZephyrLoggerChannel_Create(ZephyrLogger_Instance);
    return 0;
}

static inline struct SolidSyslogSender* ZephyrLogger_CreateSender(void)
{
    static const SolidSyslogZephyrLoggerSenderCreateFunction create[SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX] = {
        [SOLIDSYSLOG_ZEPHYR_LOGGER_UDP] = SolidSyslogZephyrLoggerUdp_Create,
        [SOLIDSYSLOG_ZEPHYR_LOGGER_TCP] = SolidSyslogZephyrLoggerTcp_Create,
        [SOLIDSYSLOG_ZEPHYR_LOGGER_TLS] = SolidSyslogZephyrLoggerTls_Create,
    };
    /* Packed, and kept: a switching sender reads it for as long as it lives. */
    static struct SolidSyslogSender* senders[SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX];
    ZephyrLogger_SenderCount = 0U;
    for (size_t transport = 0U; transport < (size_t) SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX; transport++)
    {
        struct SolidSyslogSender* sender = create[transport](ZephyrLogger_Resolver);
        ZephyrLogger_SenderOf[transport] = ZEPHYR_LOGGER_NO_SENDER;
        if (sender != NULL)
        {
            ZephyrLogger_SenderOf[transport] = (uint8_t) ZephyrLogger_SenderCount;
            senders[ZephyrLogger_SenderCount] = sender;
            ZephyrLogger_SenderCount++;
        }
    }
    (void) atomic_set(
        &ZephyrLogger_SelectedSender,
        (atomic_val_t) ZephyrLogger_SenderOf[CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_BOOT_TRANSPORT]
    );
    struct SolidSyslogSender* sender = senders[0];
    if (ZephyrLogger_SenderCount > 1U)
    {
        const struct SolidSyslogSwitchingSenderConfig config = {
            .Senders = senders,
            .SenderCount = ZephyrLogger_SenderCount,
            .Selector = ZephyrLogger_SelectSender,
        };
        sender = SolidSyslogSwitchingSender_Create(&config);
    }
    return sender;
}

static uint8_t ZephyrLogger_SelectSender(void* context)
{
    (void) context;
    return (uint8_t) atomic_get(&ZephyrLogger_SelectedSender);
}

/* Kconfig numbers its choice in this order. */
enum SolidSyslogDiscardPolicy SolidSyslogZephyrLogger_GetDiscardPolicy(void* context)
{
    static const enum SolidSyslogDiscardPolicy policies[] = {
        SOLIDSYSLOG_DISCARD_POLICY_OLDEST,
        SOLIDSYSLOG_DISCARD_POLICY_NEWEST,
        SOLIDSYSLOG_DISCARD_POLICY_HALT,
    };

    (void) context;
    return policies[CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_DISCARD_POLICY];
}

static bool ZephyrLogger_IsDestinationKnown(void* context)
{
    (void) context;
    (void) k_mutex_lock(&ZephyrLogger_HostLock, K_FOREVER);
    bool isKnown = ZephyrLogger_Host[0] != '\0';
    (void) k_mutex_unlock(&ZephyrLogger_HostLock);
    return isKnown;
}

static enum SolidSyslogCaptureState ZephyrLogger_GetCaptureState(void* context)
{
    (void) context;
    return (enum SolidSyslogCaptureState) atomic_get(&ZephyrLogger_CaptureState);
}

void SolidSyslogZephyrLogger_WriteAppName(struct SolidSyslogHeaderField* field, void* context)
{
    (void) context;
    SolidSyslogHeaderField_PrintUsAscii(
        field,
        CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_APP_NAME,
        sizeof(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_APP_NAME) - 1U
    );
}

SYS_INIT(ZephyrLogger_Init, APPLICATION, CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_INIT_PRIORITY);
