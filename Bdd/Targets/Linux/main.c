#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdbool.h>

#include "BddTargetAppName.h"
#include "BddTargetCommandLine.h"
#include "BddTargetEnterpriseId.h"
#include "BddTargetInteractive.h"
#include "BddTargetIps.h"
#include "BddTargetIsolatedCaller.h"
#include "BddTargetKey.h"
#include "BddTargetSecurityPolicy.h"
#include "BddTargetLanguage.h"
#include "BddTargetMessageSettings.h"
#include "BddTargetMtlsConfig.h"
#include "BddTargetServiceThread.h"
#include "BddTargetStderrErrorHandler.h"
#include "BddTargetStoreReady.h"
#include "BddTargetStoreSettings.h"
#include "BddTargetSwitchConfig.h"
#include "BddTargetTlsConfig.h"
#include "BddTargetTlsSender.h"
#include "SolidSyslog.h"
#include "SolidSyslogStdAtomicCounter.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogCircularBuffer.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogFileBlockDevice.h"
#include "SolidSyslogBlockStore.h"
#include "SolidSyslogMetaSd.h"
#include "SolidSyslogOriginSd.h"
#include "SolidSyslogTimeQualitySd.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogPosixClock.h"
#include "SolidSyslogPosixFile.h"
#include "SolidSyslogPosixHostname.h"
#include "SolidSyslogPassthroughBuffer.h"
#include "SolidSyslogPosixMutex.h"
#include "SolidSyslogPosixProcessId.h"
#include "SolidSyslogPosixSleep.h"
#include "SolidSyslogPosixSysUpTime.h"
#include "SolidSyslogPosixResolver.h"
#include "SolidSyslogPosixAddress.h"
#include "SolidSyslogPosixChannelReceiver.h"
#include "SolidSyslogPosixDatagram.h"
#include "SolidSyslogPosixDualStackDatagram.h"
#include "SolidSyslogPosixDualStackResolver.h"
#include "SolidSyslogPosixTcpStream.h"
#include "SolidSyslogSharedScratch.h"
#include "SolidSyslogSwitchingSender.h"
#include "SolidSyslogStreamSender.h"
#include "SolidSyslogUdpSender.h"
#include "SolidSyslogTimeQuality.h"

struct SolidSyslogStore;

enum
{
    BDD_TARGET_BUFFER_MESSAGES = 10,
    CHANNEL_SOCKET_PATH_SIZE = 64,
    CHANNEL_SOCKET_MODE = 0600
};

/* The compose service name of the collector, which resolves to its IPv4 address
   and, on a network that has IPv6, to its IPv6 one as well. */
static const char* const DEFAULT_COLLECTOR_HOST = "syslog-ng";
static const char* const STORE_PATH_PREFIX = "/tmp/STORE";
static const char* const THRESHOLD_MARKER_PATH = "/tmp/solidsyslog_threshold_marker.log";
static struct SolidSyslogFile* storeFile;
static struct SolidSyslogBlockDevice* storeBlockDevice;
static struct SolidSyslogStream* plainTcpStream;
static struct SolidSyslogAddress* plainTcpAddress;
static struct SolidSyslogSender* plainTcpSender;
static struct SolidSyslogSender* udpSender;
static struct SolidSyslogSender* switchingSender;
static struct SolidSyslogDatagram* udpDatagram;
static struct SolidSyslogAddress* udpAddress;
static struct SolidSyslogResolver* sharedResolver;
/* Which resolver and datagram CreateSender wired, so DestroySender releases
   the same ones. */
static bool dualStack;
/* Holds the created at-rest SecurityPolicy handle so DestroyStore can release
 * it. The keyed policies (hmac-sha256, aes-256-gcm) need the handle to destroy;
 * crc16 is dispatched by name to its singleton Destroy, and null needs no
 * cleanup. */
static struct SolidSyslogSecurityPolicy* securityPolicy;

static void GetTimeQuality(struct SolidSyslogTimeQuality* timeQuality)
{
    timeQuality->TzKnown = true;
    timeQuality->IsSynced = true;
    timeQuality->SyncAccuracyMicroseconds = SOLIDSYSLOG_SYNC_ACCURACY_OMIT;
}

static volatile bool shutdown_flag;
static struct SolidSyslog* solidSyslog;
static struct SolidSyslogMutex* bufferMutex;
static struct SolidSyslogPosixChannelReceiver* channelReceiver;
static char channelSocketPath[CHANNEL_SOCKET_PATH_SIZE];
static int ownArgc;
static char** ownArgv;
static uint8_t bufferRing[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES(BDD_TARGET_BUFFER_MESSAGES)];

static void* ServiceThreadEntry(void* arg)
{
    volatile bool* shutdown = (volatile bool*) arg;
    BddTargetServiceThread_Run(solidSyslog, shutdown, SolidSyslogPosix_Sleep);
    return NULL;
}

/* The passthrough wiring has no service thread: the task that logs services
   the logger after each record, which is where its reports go out. */
static void ServiceOnTheLoggingTask(struct SolidSyslog* handle)
{
    (void) SolidSyslog_Service(handle);
}

static bool IsPassthrough(const struct BddTargetOptions* options)
{
    return strcmp(options->Buffer, "passthrough") == 0;
}

/* Under passthrough the record goes straight from Log to the sender, with
   nothing queued; otherwise the interactive thread logs into a queue the
   service thread drains. */
static struct SolidSyslogBuffer* CreateBuffer(const struct BddTargetOptions* options, struct SolidSyslogSender* sender)
{
    struct SolidSyslogBuffer* buffer = NULL;

    if (IsPassthrough(options))
    {
        buffer = SolidSyslogPassthroughBuffer_Create(sender);
    }
    else
    {
        bufferMutex = SolidSyslogPosixMutex_Create();
        buffer = SolidSyslogCircularBuffer_Create(
            bufferMutex,
            bufferRing,
            sizeof(bufferRing),
            BddTargetStoreSettings_GetDiscardPolicy,
            NULL
        );
    }

    return buffer;
}

static void DestroyBuffer(struct SolidSyslogBuffer* buffer, const struct BddTargetOptions* options)
{
    if (IsPassthrough(options))
    {
        SolidSyslogPassthroughBuffer_Destroy(buffer);
    }
    else
    {
        SolidSyslogCircularBuffer_Destroy(buffer);
        SolidSyslogPosixMutex_Destroy(bufferMutex);
    }
}

static bool IsDualStack(const struct BddTargetOptions* options)
{
    return strcmp(options->Addressing, "dual-stack") == 0;
}

/* Under dual-stack addressing the resolver answers in either address family
   and the datagram sends to either; the address and the TCP stream are the
   same classes both ways, since they serve both families already. */
static struct SolidSyslogSender* CreateSender(const struct BddTargetOptions* options)
{
    bool mtlsModeActive = (strcmp(options->Transport, "mtls") == 0);

    dualStack = IsDualStack(options);
    sharedResolver = dualStack ? SolidSyslogPosixDualStackResolver_Create() : SolidSyslogPosixResolver_Create();
    struct SolidSyslogResolver* resolver = sharedResolver;

    udpDatagram = dualStack ? SolidSyslogPosixDualStackDatagram_Create() : SolidSyslogPosixDatagram_Create();
    udpAddress = SolidSyslogPosixAddress_Create();
    static struct SolidSyslogUdpSenderConfig udpConfig = {0};
    udpConfig.Resolver = resolver;
    udpConfig.Datagram = udpDatagram;
    udpConfig.Address = udpAddress;
    udpConfig.Endpoint = BddTargetMessageSettings_GetEndpoint;
    udpConfig.EndpointVersion = BddTargetMessageSettings_GetEndpointVersion;
    udpSender = SolidSyslogUdpSender_Create(&udpConfig);

    plainTcpStream = SolidSyslogPosixTcpStream_Create(NULL);
    plainTcpAddress = SolidSyslogPosixAddress_Create();
    static struct SolidSyslogStreamSenderConfig tcpConfig = {0};
    tcpConfig.Resolver = resolver;
    tcpConfig.Stream = plainTcpStream;
    tcpConfig.Address = plainTcpAddress;
    tcpConfig.Endpoint = BddTargetMessageSettings_GetEndpoint;
    tcpConfig.EndpointVersion = BddTargetMessageSettings_GetEndpointVersion;
    plainTcpSender = SolidSyslogStreamSender_Create(&tcpConfig);

    struct SolidSyslogSender* tlsSender = BddTargetTlsSender_Create(resolver, mtlsModeActive);

    static struct SolidSyslogSender* inners[BDD_TARGET_SWITCH_COUNT];
    inners[BDD_TARGET_SWITCH_UDP] = udpSender;
    inners[BDD_TARGET_SWITCH_TCP] = plainTcpSender;
    inners[BDD_TARGET_SWITCH_TLS] = tlsSender;

    static struct SolidSyslogSwitchingSenderConfig switchConfig = {0};
    switchConfig.Senders = inners;
    switchConfig.SenderCount = BDD_TARGET_SWITCH_COUNT;
    switchConfig.Selector = BddTargetSwitchConfig_Selector;

    BddTargetSwitchConfig_SetByName(options->Transport);
    switchingSender = SolidSyslogSwitchingSender_Create(&switchConfig);
    return switchingSender;
}

static void OnHalt(void* context)
{
    (void) context;
    if (BddTargetStoreSettings_HaltExit())
    {
        _exit(2);
    }
}

static void OnThresholdCrossed(void* context)
{
    (void) context;
    FILE* fp = fopen(THRESHOLD_MARKER_PATH, "a");
    if (fp != NULL)
    {
        fputs("crossed\n", fp);
        fclose(fp);
    }
}

static struct SolidSyslogStore* CreateStore(const struct BddTargetOptions* options)
{
    bool useFile = (strcmp(options->Store, "file") == 0);
    struct SolidSyslogStore* store = SolidSyslogNullStore_Get();

    if (useFile)
    {
        storeFile = SolidSyslogPosixFile_Create();

        storeBlockDevice =
            SolidSyslogFileBlockDevice_Create(storeFile, STORE_PATH_PREFIX, BddTargetStoreSettings_MaxBlockSize());

        securityPolicy = BddTargetSecurityPolicy_Create();
        static struct SolidSyslogBlockStoreConfig storeConfig = {0};
        storeConfig.BlockDevice = storeBlockDevice;
        storeConfig.MaxBlocks = BddTargetStoreSettings_MaxBlocks();
        storeConfig.GetDiscardPolicy = BddTargetStoreSettings_GetDiscardPolicy;
        storeConfig.SecurityPolicy = securityPolicy;
        storeConfig.GetCapacityThreshold = BddTargetStoreSettings_GetCapacityThreshold;
        storeConfig.OnThresholdCrossed = OnThresholdCrossed;
        storeConfig.ThresholdContext = NULL;

        store = SolidSyslogBlockStore_Create(&storeConfig);
    }

    return store;
}

static void DestroySender(void)
{
    SolidSyslogSwitchingSender_Destroy(switchingSender);
    BddTargetTlsSender_Destroy();
    SolidSyslogStreamSender_Destroy(plainTcpSender);
    SolidSyslogPosixAddress_Destroy(plainTcpAddress);
    SolidSyslogPosixTcpStream_Destroy(plainTcpStream);
    SolidSyslogUdpSender_Destroy(udpSender);
    SolidSyslogPosixAddress_Destroy(udpAddress);
    if (dualStack)
    {
        SolidSyslogPosixDualStackDatagram_Destroy(udpDatagram);
        SolidSyslogPosixDualStackResolver_Destroy(sharedResolver);
    }
    else
    {
        SolidSyslogPosixDatagram_Destroy(udpDatagram);
        SolidSyslogPosixResolver_Destroy(sharedResolver);
    }
}

static void DestroyStore(struct SolidSyslogStore* store, const struct BddTargetOptions* options)
{
    bool useFile = (strcmp(options->Store, "file") == 0);

    if (useFile)
    {
        SolidSyslogBlockStore_Destroy(store);
        SolidSyslogFileBlockDevice_Destroy(storeBlockDevice);
        BddTargetSecurityPolicy_Destroy(securityPolicy);
        securityPolicy = NULL;
        SolidSyslogPosixFile_Destroy(storeFile);
    }
    /* else: NullStore is shared and immutable - nothing to destroy. */
}

/* The collector's host and port are all this target takes from
   BddTargetMessageSettings: its message comes from the command line. */
static bool SetCollector(const char* name, const char* value)
{
    bool isCollector = (strcmp(name, "host") == 0) || (strcmp(name, "port") == 0);
    return isCollector && BddTargetMessageSettings_SetByName(name, value);
}

/* `set isolated` runs the isolated caller. Otherwise the owners of `set`
   names on this target, tried in turn: the error handler's own knob, the demo
   key, the store's readiness, the collector's host and port, then everything
   BddTargetTlsConfig owns. */
static bool OnSet(const char* name, const char* value)
{
    if (strcmp(name, "isolated") == 0)
    {
        return BddTargetIsolatedCaller_Run(channelReceiver, channelSocketPath, value, ownArgc, ownArgv);
    }
    bool applied = BddTargetStderrErrorHandler_SetByName(name, value);
    if (!applied)
    {
        applied = BddTargetKey_SetByName(name, value);
    }
    if (!applied)
    {
        applied = BddTargetStoreReady_SetByName(name, value);
    }
    if (!applied)
    {
        applied = SetCollector(name, value);
    }
    if (!applied)
    {
        applied = BddTargetTlsConfig_SetByName(name, value);
    }
    return applied;
}

int main(int argc, char* argv[])
{
    if (BddTargetIsolatedCaller_IsCaller(argc, argv[1]))
    {
        return BddTargetIsolatedCaller_Main(argc, argv);
    }
    ownArgc = argc;
    ownArgv = argv;

    BddTargetStderrErrorHandler_Install();
    BddTargetStderrErrorHandler_SetTlsSource(BddTargetTlsSender_ErrorSource());

    /* BDD harness can override the TLS/mTLS host (defaults to "syslog-ng",
       the Linux compose service name). Same env-var contract as the Windows
       example so behave can target either oracle. */
    BddTargetTlsConfig_SetHost(getenv("SOLIDSYSLOG_BDD_TLS_HOST"));
    BddTargetMtlsConfig_SetHost(getenv("SOLIDSYSLOG_BDD_MTLS_HOST"));
    BddTargetMessageSettings_Reset(DEFAULT_COLLECTOR_HOST);

    struct BddTargetOptions options;
    if (BddTargetCommandLine_Parse(argc, argv, &options) != 0)
    {
        return 1;
    }

    /* Before the store is created, so a scenario expecting an ERROR from its
       Create can say so - a `set` at the prompt arrives too late for that. */
    (void) BddTargetStderrErrorHandler_SetByName("errors-fatal", options.ErrorsFatal);

    /* Honour --app-name when supplied (BDD scenarios pin it for record-size
       parity across runners); otherwise derive from argv[0] as before. */
    BddTargetAppName_Set((options.AppName != NULL) ? options.AppName : argv[0]);

    struct SolidSyslogSender* sender = CreateSender(&options);
    struct SolidSyslogStore* store = CreateStore(&options);

    struct SolidSyslogBuffer* buffer = CreateBuffer(&options, sender);
    struct SolidSyslogAtomicCounter* counter = SolidSyslogStdAtomicCounter_Create();
    struct SolidSyslogMetaSdConfig metaConfig = {
        .Counter = counter,
        .GetSysUpTime = SolidSyslogPosix_GetSysUpTime,
        .GetLanguage = BddTargetLanguage_Get,
    };
    struct SolidSyslogStructuredData* metaSd = SolidSyslogMetaSd_Create(&metaConfig);

    struct SolidSyslogStructuredData* timeQuality = SolidSyslogTimeQualitySd_Create(GetTimeQuality);
    struct SolidSyslogOriginSdConfig originConfig = {
        .Software = "SolidSyslogBddTarget",
        .SwVersion = "0.7.0",
        .EnterpriseId = BDD_TARGET_ENTERPRISE_ID,
        .GetIpCount = BddTargetIps_Count,
        .GetIpAt = BddTargetIps_At,
    };
    struct SolidSyslogStructuredData* originSd = SolidSyslogOriginSd_Create(&originConfig);

    struct SolidSyslogStructuredData* sdList[3] = {metaSd, timeQuality, originSd};
    size_t sdCount = BddTargetStoreSettings_NoSd() ? 1 : 3;

    /* This target logs through the shared scratch, so every scenario runs the
       library's own flows under it. Its mutex is separate from the buffer's,
       which is taken inside it. */
    struct SolidSyslogMutex* scratchMutex = SolidSyslogPosixMutex_Create();
    struct SolidSyslogScratch* scratch = SolidSyslogSharedScratch_Create(scratchMutex);

    struct SolidSyslogConfig config = {
        .Buffer = buffer,
        .Sender = sender,
        .Clock = SolidSyslogPosix_GetTimestamp,
        .GetHostname = SolidSyslogPosix_GetHostname,
        .GetAppName = BddTargetAppName_Get,
        .GetProcessId = SolidSyslogPosix_GetProcessId,
        .Store = store,
        .Sd = sdList,
        .SdCount = sdCount,
        .GetDiscardPolicy = BddTargetStoreSettings_GetDiscardPolicy,
        .OnHalt = OnHalt,
        .IsEventReportingOn = BddTargetStoreSettings_IsEventReportingOn,
        .Scratch = scratch,
        .IsStoreReady = BddTargetStoreReady_Is,
    };
    solidSyslog = SolidSyslog_Create(&config);

    /* Where an isolated caller's requests arrive. The path is this process's
       own, so targets running side by side do not take each other's. */
    (void) snprintf(channelSocketPath, sizeof(channelSocketPath), "/tmp/solidsyslog-bdd-%ld.sock", (long) getpid());
    struct SolidSyslogPosixChannelReceiverConfig receiverConfig = {
        .Logger = solidSyslog,
        .SocketPath = channelSocketPath,
        .Mode = CHANNEL_SOCKET_MODE,
    };
    channelReceiver = SolidSyslogPosixChannelReceiver_Create(&receiverConfig);

    shutdown_flag = false;
    bool passthrough = IsPassthrough(&options);

    pthread_t serviceThread = 0;
    if (!passthrough)
    {
        pthread_create(&serviceThread, NULL, ServiceThreadEntry, (void*) &shutdown_flag);
    }

    struct SolidSyslogMessage message = {
        .Facility = options.Facility,
        .Severity = options.Severity,
        .MessageId = options.MessageId,
        .Msg = options.Msg,
    };

    BddTargetInteractive_Run(
        solidSyslog,
        &message,
        stdin,
        BddTargetSwitchConfig_SetByName,
        OnSet,
        NULL,
        passthrough ? ServiceOnTheLoggingTask : NULL
    );

    shutdown_flag = true;
    if (!passthrough)
    {
        pthread_join(serviceThread, NULL);
    }

    SolidSyslogPosixChannelReceiver_Destroy(channelReceiver);
    SolidSyslog_Destroy(solidSyslog);
    SolidSyslogSharedScratch_Destroy(scratch);
    SolidSyslogPosixMutex_Destroy(scratchMutex);
    SolidSyslogOriginSd_Destroy(originSd);
    SolidSyslogTimeQualitySd_Destroy(timeQuality);
    SolidSyslogMetaSd_Destroy(metaSd);
    SolidSyslogStdAtomicCounter_Destroy(counter);
    DestroyStore(store, &options);
    DestroyBuffer(buffer, &options);
    DestroySender();

    return 0;
}
