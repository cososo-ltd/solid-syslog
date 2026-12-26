/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrLogger.h"
#include "SolidSyslogZephyrLoggerApplication.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/init.h>

#include "SolidSyslogCircularBuffer.h"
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

/* The logger's own elements, and then the application's. An element the
 * build leaves out is a NULL here, which the logger skips. */
enum
{
    ZEPHYR_LOGGER_SD_META,
    ZEPHYR_LOGGER_SD_TIME_QUALITY,
    ZEPHYR_LOGGER_SD_ORIGIN,
    ZEPHYR_LOGGER_SD_APPLICATION
};

enum
{
    ZEPHYR_LOGGER_SD_COUNT = ZEPHYR_LOGGER_SD_APPLICATION + CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT
};

enum
{
    ZEPHYR_LOGGER_NO_SENDER = UINT8_MAX
};

typedef struct SolidSyslogSender* (*SolidSyslogZephyrLoggerSenderCreateFunction)(struct SolidSyslogResolver* resolver);

static int ZephyrLogger_Init(void);
static inline struct SolidSyslogSender* ZephyrLogger_CreateSender(void);
static uint8_t ZephyrLogger_SelectSender(void* context);
static inline void ZephyrLogger_ForgetCollector(void);
static inline void ZephyrLogger_ResetToKconfig(struct SolidSyslogZephyrLoggerCollector* collector);
static bool ZephyrLogger_IsDestinationKnown(void* context);
static inline void ZephyrLogger_RefreshCollector(void);
static void ZephyrLogger_AskForCollector(uint32_t version);
static inline void ZephyrLogger_FallBackIfTransportNotBuilt(struct SolidSyslogZephyrLoggerCollector* collector);
static inline bool ZephyrLogger_TransportIsBuilt(enum SolidSyslogZephyrLoggerTransport transport);
static inline void ZephyrLogger_ReportBadConfig(enum SolidSyslogZephyrLoggerErrors code);
static inline void ZephyrLogger_FillEmptyTlsPeerName(struct SolidSyslogZephyrLoggerCollector* collector);
static inline void ZephyrLogger_CopyNameIfEmpty(char* name, const char* from);

static struct SolidSyslogMutex* ZephyrLogger_Mutex;
static struct SolidSyslogBuffer* ZephyrLogger_RingBuffer;
static struct SolidSyslogBuffer* ZephyrLogger_Buffer;
static struct SolidSyslogResolver* ZephyrLogger_Resolver;
/* How many senders the build holds, and where each transport's is among them. */
static size_t ZephyrLogger_SenderCount;
static uint8_t ZephyrLogger_SenderOf[SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX];
static struct SolidSyslogSender* ZephyrLogger_Sender;
static struct SolidSyslogAtomicCounter* ZephyrLogger_Counter;
static struct SolidSyslogStructuredData* ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_COUNT];
static struct SolidSyslog* ZephyrLogger_Instance;
/* The application's collector as it last answered, the version the logger
 * asked at, and whether it has asked at all. Each is written and read on the
 * thread that services the logger, and its senders read no other copy. */
static struct SolidSyslogZephyrLoggerCollector ZephyrLogger_Collector;
static uint32_t ZephyrLogger_CollectorVersion;
static bool ZephyrLogger_HasAskedForCollector;
const struct SolidSyslogErrorSource SolidSyslogZephyrLoggerErrorSource = {
    "ZephyrLogger",
    SolidSyslogZephyrLoggerErrors_Name
};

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

/* The application's port, or the one Kconfig names for the transport that asks. */
void SolidSyslogZephyrLogger_GetEndpoint(struct SolidSyslogEndpoint* endpoint, uint16_t kconfigPort)
{
    SolidSyslogEndpointHost_String(endpoint->Host, ZephyrLogger_Collector.Host, sizeof(ZephyrLogger_Collector.Host));
    endpoint->Port = kconfigPort;
    if (ZephyrLogger_Collector.Port != 0U)
    {
        endpoint->Port = ZephyrLogger_Collector.Port;
    }
}

uint32_t SolidSyslogZephyrLogger_GetEndpointVersion(void* context)
{
    (void) context;
    return ZephyrLogger_CollectorVersion;
}

const char* SolidSyslogZephyrLogger_GetTlsPeerName(void)
{
    return ZephyrLogger_Collector.TlsPeerName;
}

static int ZephyrLogger_Init(void)
{
    static uint8_t ring[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES((size_t) CONFIG_SOLIDSYSLOG_LOGGER_BUFFER_MESSAGES)];
    SolidSyslogZephyrLoggerErrorHandler_Install();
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
    ZephyrLogger_ForgetCollector();
    ZephyrLogger_Counter = SolidSyslogZephyrAtomicCounter_Create();
    const struct SolidSyslogMetaSdConfig metaConfig = {
        .Counter = ZephyrLogger_Counter,
        .GetSysUpTime = SolidSyslogZephyr_GetSysUpTime,
    };
    ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_META] = SolidSyslogMetaSd_Create(&metaConfig);
    ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_TIME_QUALITY] = SolidSyslogZephyrLoggerTimeQuality_Create();
    ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_ORIGIN] = SolidSyslogZephyrLoggerOrigin_Create();
    SolidSyslogZephyrLoggerStructuredData_Get(&ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_APPLICATION]);
    const struct SolidSyslogConfig config = {
        .Buffer = ZephyrLogger_Buffer,
        .Sender = ZephyrLogger_Sender,
        .Clock = SolidSyslogZephyr_GetTimestamp,
        .GetHostname = SolidSyslogZephyr_GetHostname,
        .GetAppName = SolidSyslogZephyrLogger_GetAppName,
        .Store = SolidSyslogZephyrLoggerStore_Create(),
        .Scratch = SolidSyslogZephyrLoggerScratch_Create(),
        .Sd = ZephyrLogger_Sd,
        .SdCount = (size_t) ZEPHYR_LOGGER_SD_COUNT,
        .GetDiscardPolicy = SolidSyslogZephyrLogger_GetDiscardPolicy,
        .IsDestinationKnown = ZephyrLogger_IsDestinationKnown,
        .GetCaptureState = SolidSyslogZephyrLoggerCapture_GetState,
        .IsStoreReady = SolidSyslogZephyrLoggerStoreReadiness_IsReady,
    };
    ZephyrLogger_Instance = SolidSyslog_Create(&config);
    SolidSyslogZephyrLoggerChannel_Create(ZephyrLogger_Instance);
    return 0;
}

static inline struct SolidSyslogSender* ZephyrLogger_CreateSender(void)
{
    static const SolidSyslogZephyrLoggerSenderCreateFunction create[SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX] = {
        [SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_UDP] = SolidSyslogZephyrLoggerUdp_Create,
        [SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TCP] = SolidSyslogZephyrLoggerTcp_Create,
        [SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TLS] = SolidSyslogZephyrLoggerTls_Create,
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
    return ZephyrLogger_SenderOf[ZephyrLogger_Collector.Transport];
}

/* Nothing is asked of the application as the logger is created. It may not
 * have its answer that early, nor a handler installed for what the answer
 * earns, so the logger asks before the first record it sends. */
static inline void ZephyrLogger_ForgetCollector(void)
{
    ZephyrLogger_ResetToKconfig(&ZephyrLogger_Collector);
    ZephyrLogger_HasAskedForCollector = false;
}

/* Kconfig's transport and nothing else, which is what the application is handed. */
static inline void ZephyrLogger_ResetToKconfig(struct SolidSyslogZephyrLoggerCollector* collector)
{
    (void) memset(collector, 0, sizeof(*collector));
    collector->Transport = (enum SolidSyslogZephyrLoggerTransport) CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT;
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
    return policies[CONFIG_SOLIDSYSLOG_LOGGER_DISCARD_POLICY];
}

/* Core asks before each record it offers the sender, so this is where the
 * logger looks for a change, and one send works from one collector. */
static bool ZephyrLogger_IsDestinationKnown(void* context)
{
    (void) context;
    ZephyrLogger_RefreshCollector();
    return ZephyrLogger_Collector.Host[0] != '\0';
}

static inline void ZephyrLogger_RefreshCollector(void)
{
    uint32_t version = SolidSyslogZephyrLogger_GetCollectorVersion();
    if ((!ZephyrLogger_HasAskedForCollector) || (version != ZephyrLogger_CollectorVersion))
    {
        ZephyrLogger_AskForCollector(version);
    }
}

/* What the application leaves is settled here, so the senders read a
 * collector that is whole. */
static void ZephyrLogger_AskForCollector(uint32_t version)
{
    struct SolidSyslogZephyrLoggerCollector* collector = &ZephyrLogger_Collector;
    ZephyrLogger_ResetToKconfig(collector);
    SolidSyslogZephyrLogger_GetCollector(collector);
    ZephyrLogger_FallBackIfTransportNotBuilt(collector);
    ZephyrLogger_FillEmptyTlsPeerName(collector);
    ZephyrLogger_CollectorVersion = version;
    ZephyrLogger_HasAskedForCollector = true;
}

static inline void ZephyrLogger_FallBackIfTransportNotBuilt(struct SolidSyslogZephyrLoggerCollector* collector)
{
    if (!ZephyrLogger_TransportIsBuilt(collector->Transport))
    {
        ZephyrLogger_ReportBadConfig(SOLIDSYSLOG_ZEPHYR_LOGGER_ERROR_TRANSPORT_NOT_BUILT);
        collector->Transport = (enum SolidSyslogZephyrLoggerTransport) CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT;
        /* The port was for the transport the application asked for. */
        collector->Port = 0U;
    }
}

/* The application wrote it, so it may be none of the enum's. */
static inline bool ZephyrLogger_TransportIsBuilt(enum SolidSyslogZephyrLoggerTransport transport)
{
    size_t index = (size_t) transport;
    return (index < (size_t) SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_MAX) &&
           (ZephyrLogger_SenderOf[index] != ZEPHYR_LOGGER_NO_SENDER);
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

/* A peer the application does not name has Kconfig's name, and the host where
 * Kconfig names none. Zephyr reads the name to its terminator, so one the
 * application left out is put in. */
static inline void ZephyrLogger_FillEmptyTlsPeerName(struct SolidSyslogZephyrLoggerCollector* collector)
{
    collector->TlsPeerName[sizeof(collector->TlsPeerName) - 1U] = '\0';
    ZephyrLogger_CopyNameIfEmpty(collector->TlsPeerName, SolidSyslogZephyrLoggerTls_GetKconfigPeerName());
    ZephyrLogger_CopyNameIfEmpty(collector->TlsPeerName, collector->Host);
}

static inline void ZephyrLogger_CopyNameIfEmpty(char* name, const char* from)
{
    if (name[0] == '\0')
    {
        size_t length = 0U;
        while ((length < ((size_t) SOLIDSYSLOG_MAX_HOST_SIZE - 1U)) && (from[length] != '\0'))
        {
            name[length] = from[length];
            length++;
        }
        name[length] = '\0';
    }
}

void SolidSyslogZephyrLogger_GetAppName(struct SolidSyslogHeaderField* field, void* context)
{
    (void) context;
    SolidSyslogHeaderField_PrintUsAscii(
        field,
        CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME,
        sizeof(CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME) - 1U
    );
}

SYS_INIT(ZephyrLogger_Init, APPLICATION, CONFIG_SOLIDSYSLOG_LOGGER_INIT_PRIORITY);
