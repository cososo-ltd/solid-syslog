/* The BDD-target pipeline the RTOS targets share - see BddTargetRtosPipeline.h.
 *
 * Everything here is platform-independent; the network backend each target
 * wires stays in its main.c behind the BddTargetRtosPipelineConfig seam. */

#include "BddTargetRtosPipeline.h"

#include "BddTargetBoard.h"
#include "BddTargetBoardClock.h"
#include "BddTargetOsPrimitives.h"

#include "BddTargetBlockFiles.h"
#include "BddTargetEnterpriseId.h"
#include "BddTargetErrorText.h"
#include "BddTargetInteractive.h"
#include "BddTargetIps.h"
#include "BddTargetKey.h"
#include "BddTargetLanguage.h"
#include "BddTargetSwitchConfig.h"
#include "BddTargetTlsConfig.h"
#include "BddTargetMessageSettings.h"
#include "BddTargetSecurityPolicy.h"
#include "BddTargetStoreSettings.h"
#include "BddTargetTlsSender.h"

#include "SolidSyslog.h"
#include "SolidSyslogAtomicCounter.h"
#include "SolidSyslogBlockStore.h"
#include "SolidSyslogCircularBuffer.h"
#include "SolidSyslogConfig.h"
#include "SolidSyslogEndpoint.h"
#include "SolidSyslogEndpointHost.h"
#include "SolidSyslogError.h"
#include "SolidSyslogFileBlockDevice.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogMetaSd.h"
#include "SolidSyslogMutex.h"
#include "SolidSyslogNullBlockDevice.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogOriginSd.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTimeQuality.h"
#include "SolidSyslogTimeQualitySd.h"
#include "SolidSyslogTunables.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* The injected platform seam - set once via BddTargetRtosPipeline_SetConfig
 * before the tasks run. */
static const struct BddTargetRtosPipelineConfig* g_config = NULL;

/* CircularBuffer + a mutex from the OS seam for cross-task emission. 8
 * max-sized messages
 * are comfortably above the 3-message BDD scenarios. */
enum
{
    BDD_TARGET_BUFFER_MESSAGES = 8
};

static uint8_t bufferRing[SOLIDSYSLOG_CIRCULAR_BUFFER_RING_BYTES(BDD_TARGET_BUFFER_MESSAGES)];

/* Lifecycle mutex serialises SolidSyslog_Service against the rebuild path
 * (`set store file` swaps NullStore for the file-backed BlockStore) and against
 * teardown. solidSyslogTeardown is set inside the critical section so Service
 * observes it atomically with the destroy and self-deletes before the mutex
 * goes. */
static struct SolidSyslogMutex* lifecycleMutex = NULL;
static struct SolidSyslog* solidSyslog = NULL;
static volatile bool solidSyslogReady = false;
static volatile bool solidSyslogTeardown = false;

/* File-backed store storage. Lives in .bss so it persists across the `set store
 * file` rebuild; only populated when that command fires. STORE_PATH_PREFIX is
 * "/STORE" unless the target's build says otherwise - sequence-numbered filenames land at the volume root as
 * /STORE00.log, /STORE01.log, ... which fit 8.3 short-filename mode. The leading
 * slash makes the path absolute: ChaN-FatFs treats it as the default-drive root
 * (unchanged behaviour), and FreeRTOS-Plus-FAT's ff_stdio requires an absolute
 * path when ffconfigHAS_CWD is 0 (its prvABSPath is a pass-through). */
static const char STORE_PATH_PREFIX[] = BDD_TARGET_STORE_PATH_PREFIX;

static struct SolidSyslogFile* storeFile = NULL;
static struct SolidSyslogBlockDevice* storeBlockDevice = NULL;
static struct SolidSyslogStore* currentStore = NULL;
static bool currentStoreIsFile = false;

/* The store settings the harness sends before `set store file` live in
 * BddTargetStoreSettings. currentPolicy holds the at-rest policy
 * RebuildWithFileStore created so DestroyCurrentStore can release it. Which
 * crypto pack builds it is BddTargetSecurityPolicy's business, not this file's. */
static struct SolidSyslogSecurityPolicy* currentPolicy = NULL;

/* Holds the final SolidSyslog config so the rebuild path can rewrite .Store and
 * pass the same struct back into SolidSyslog_Create. */
static struct SolidSyslogConfig solidSyslogConfig;
static struct SolidSyslogStructuredData* sdList[3];
static struct SolidSyslogAtomicCounter* atomicCounter = NULL;
static struct SolidSyslogStructuredData* metaSd = NULL;
static struct SolidSyslogStructuredData* timeQualitySd = NULL;
static struct SolidSyslogStructuredData* originSd = NULL;

static struct SolidSyslogBuffer* buffer = NULL;
static struct SolidSyslogMutex* bufferMutex = NULL;

/* Service task handle is self-registered by ServiceTask so the interactive task
 * can report its peak stack alongside its own on `quit` and bound the teardown
 * wait on a real "service stopped" signal. */
static BddTargetThread serviceTaskHandle = NULL;
/* The task awaiting ServiceTask's exit during teardown; ServiceTask notifies it
 * the instant before it self-deletes. */
static BddTargetThread serviceStopWaiter = NULL;

/* Upper bound on the teardown wait for ServiceTask to self-delete. */
enum
{
    SERVICE_STOP_TIMEOUT_MS = 1000,
};

static bool OnSet(const char* name, const char* value);
static bool ReportStoreMedium(void);
static bool RebuildWithFileStore(void);
static struct SolidSyslogBlockDevice* CreateStoreBlockDevice(void);
static void DestroyCurrentStore(void);
static void DestroyStoreBlockDevice(void);
static void OnHalt(void* context);
static void OnThresholdCrossed(void* context);
static void OnBlocks(void);
static void TeardownAll(void);
static void GetTimeQuality(struct SolidSyslogTimeQuality* timeQuality);
static void ErrorHandlerEx(void* context, const struct SolidSyslogErrorEvent* event);
static void WriteConsoleLine(const char* line, size_t length);

void BddTargetRtosPipeline_Sleep(uint32_t milliseconds)
{
    /* Kept as a named function because main.c and the TLS sender pass it as a
     * SolidSyslogSleepFunction callback. */
    BddTargetOsPrimitives_Sleep(milliseconds);
}

/* Room for the longest report line the handler formats; a longer one is cut,
 * not split. */
enum
{
    REPORT_LINE_CAPACITY = 256
};

void BddTargetRtosPipeline_SetConfig(const struct BddTargetRtosPipelineConfig* config)
{
    g_config = config;
}

/* The time comes from the board. Until the board knows it - and a board with
 * no clock never does - RFC 5424 section 6.2.3.1 mandates NILVALUE TIMESTAMP,
 * which is what the board's zeroed timestamp becomes, and the timeQuality SD
 * reports tzKnown=0, isSynced=0. Once the board knows the time, it is assumed
 * to have been set in UTC by the harness, from the clock of the machine the
 * harness runs on (section 7.1), which is the only use of `set time`. The
 * accuracy is not measured, so syncAccuracy is omitted. */
static void GetTimeQuality(struct SolidSyslogTimeQuality* timeQuality)
{
    bool knowsTheTime = BddTargetBoardClock_IsSet();
    timeQuality->TzKnown = knowsTheTime;
    timeQuality->IsSynced = knowsTheTime;
    timeQuality->SyncAccuracyMicroseconds = SOLIDSYSLOG_SYNC_ACCURACY_OMIT;
}

void BddTargetRtosPipeline_GetEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    BddTargetMessageSettings_GetEndpoint(endpoint, context);
}

uint32_t BddTargetRtosPipeline_GetEndpointVersion(void* context)
{
    return BddTargetMessageSettings_GetEndpointVersion(context);
}

static void ErrorHandlerEx(void* context, const struct SolidSyslogErrorEvent* event)
{
    (void) context;
    const char* sourceName = "<unknown>";
    const struct SolidSyslogErrorSource* source = event->Source;
    if (source != NULL)
    {
        sourceName = source->Name;
    }
    const char* message = BddTargetErrorText_Category(event->Category);
    /* Same marking as the hosted handler: detail codes are per-class, so a step
       needs to know the report came from the TLS-stream role before it can read
       one as a portable code. */
    const struct SolidSyslogErrorSource* tlsSource = BddTargetTlsSender_ErrorSource();
    const char* role = ((tlsSource != NULL) && (source == tlsSource)) ? "role=tls " : "";
    /* Runs on whichever thread reported, the Service thread included, so it
     * never touches stdio: see WriteConsoleLine. */
    char line[REPORT_LINE_CAPACITY];
    int formatted = snprintf(
        line,
        sizeof(line),
        "[solidsyslog] severity=%d [%s %scat=%u detail=%ld] %s %s\n",
        (int) event->Severity,
        sourceName,
        role,
        (unsigned) event->Category,
        (long) event->Detail,
        message,
        BddTargetErrorText_Detail(event)
    );
    if (formatted > 0)
    {
        size_t length = (size_t) formatted;
        if (length >= sizeof(line))
        {
            /* Truncated: keep the line a line. */
            length = sizeof(line) - 1U;
            line[length - 1U] = '\n';
        }
        WriteConsoleLine(line, length);
    }
}

/* stdio belongs to the interactive thread. This newlib is built without
 * retargetable locking, so two threads in one FILE's buffer corrupt it.
 * Anything the Service thread says is formatted locally and leaves in one write(),
 * which the console lock in _write keeps whole against the UART. */
static void WriteConsoleLine(const char* line, size_t length)
{
    (void) write(STDOUT_FILENO, line, length);
}

static bool OnSet(const char* name, const char* value)
{
    /* The message and destination settings, the demo key, and the store
       settings consumed by `set store file` are shared with every BDD target. */
    if (currentStoreIsFile && (strcmp(name, "store-path") == 0))
    {
        /* The store's device holds the prefix it was made with. */
        return false;
    }
    if (BddTargetMessageSettings_SetByName(name, value) || BddTargetKey_SetByName(name, value) ||
        BddTargetStoreSettings_SetByName(name, value))
    {
        return true;
    }
    if (strcmp(name, "transport") == 0)
    {
        BddTargetSwitchConfig_SetByName(value);
        return true;
    }
    if (strcmp(name, "time") == 0)
    {
        /* Seconds since the epoch, in UTC. Refused by a board with no clock. */
        unsigned long seconds = 0U;
        return BddTargetMessageSettings_TryParseNumber(value, &seconds) && BddTargetBoardClock_Set((uint32_t) seconds);
    }
    if (strcmp(name, "store") == 0)
    {
        /* "null" is the default state - accept it as a no-op so the harness can
         * pass --store null without special-casing. "file" triggers the rebuild
         * (one-way until the target restarts). */
        if (strcmp(value, "null") == 0)
        {
            return true;
        }
        if (strcmp(value, "file") == 0)
        {
            return RebuildWithFileStore();
        }
        if (strcmp(value, "wipe") == 0)
        {
            /* Leaves the store's medium holding no store, for a harness
             * whose medium outlives the target. Refused once the store is on
             * it, and where the harness replaces the medium itself. */
            return !currentStoreIsFile && g_config->WipeStore();
        }
        if (strcmp(value, "report") == 0)
        {
            return ReportStoreMedium();
        }
        return false;
    }
    if (strcmp(name, "isolated") == 0)
    {
        return (g_config->RunIsolatedCaller != NULL) &&
               g_config->RunIsolatedCaller(solidSyslog, BddTargetMessageSettings_Message(), value);
    }
    if (strcmp(name, "shutdown") == 0)
    {
        /* Any non-zero value triggers a full teardown then exits QEMU. The BDD
         * `the client is killed` step on a board sends `set shutdown 1`. */
        unsigned long parsed = 0U;
        if (!BddTargetMessageSettings_TryParseNumber(value, &parsed))
        {
            return false;
        }
        if (parsed != 0U)
        {
            TeardownAll();
            BddTargetBoard_Exit(0);
        }
        return true;
    }
    /* Anything left is either a TLS knob or nothing we own; the TLS module says
       which, so its table lives in one place rather than being mirrored here. */
    if (strcmp(name, "errors-fatal") == 0)
    {
        /* Accepted so a matrix scenario says the same thing on every target.
           This handler only prints - no report ends the process here - so there
           is nothing for the knob to turn off. */
        return (strcmp(value, "0") == 0) || (strcmp(value, "1") == 0);
    }
    return BddTargetTlsConfig_SetByName(name, value);
}

/* What the store's medium has been asked to do, on a target that counts it,
 * for a harness measuring what the store costs. Runs on the interactive
 * thread, so it may use stdio. The lifecycle mutex keeps the Service task,
 * which is what the counts follow, off the medium while they are read. */
static bool ReportStoreMedium(void)
{
    char text[REPORT_LINE_CAPACITY];
    SolidSyslogMutex_Lock(lifecycleMutex);
    bool described = (g_config->DescribeStoreMedium != NULL) && g_config->DescribeStoreMedium(text, sizeof(text));
    SolidSyslogMutex_Unlock(lifecycleMutex);
    if (described)
    {
        (void) printf("[store] %s\n", text);
    }
    return described;
}

/* `set store file` trigger: swap the default NullStore for a file-backed
 * BlockStore over the platform FS-mount seam. One-way until the target
 * restarts. The lifecycle mutex blocks the Service task across the
 * Destroy -> re-Create transition. */
static bool RebuildWithFileStore(void)
{
    SolidSyslogMutex_Lock(lifecycleMutex);

    /* The FS layer does NOT auto-mount on first open - mount (and
     * format-on-first-use) via the platform FS-mount seam before tearing down
     * the existing store so a mount failure leaves the target running on the
     * original NullStore (zero-disruption); return false so OnSet reports the
     * failure to the harness. */
    if (!g_config->MountStore())
    {
        SolidSyslogMutex_Unlock(lifecycleMutex);
        return false;
    }

    solidSyslogReady = false;
    SolidSyslog_Destroy(solidSyslog);
    solidSyslog = NULL;
    DestroyCurrentStore();

    storeBlockDevice = CreateStoreBlockDevice();

    struct SolidSyslogSecurityPolicy* policy = BddTargetSecurityPolicy_Create();
    currentPolicy = policy;
    struct SolidSyslogBlockStoreConfig storeConfig = {
        .BlockDevice = storeBlockDevice,
        .MaxBlocks = BddTargetStoreSettings_MaxBlocks(),
        .GetDiscardPolicy = BddTargetStoreSettings_GetDiscardPolicy,
        .SecurityPolicy = policy,
        .GetCapacityThreshold = BddTargetStoreSettings_GetCapacityThreshold,
        .OnThresholdCrossed = OnThresholdCrossed,
        .ThresholdContext = NULL,
    };
    currentStore = SolidSyslogBlockStore_Create(&storeConfig);
    currentStoreIsFile = true;

    solidSyslogConfig.Store = currentStore;
    solidSyslogConfig.GetDiscardPolicy = BddTargetStoreSettings_GetDiscardPolicy;
    solidSyslogConfig.OnHalt = OnHalt;
    /* Re-honour `set no-sd 1` if it arrived before this rebuild - target_driver.py
     * sorts `set no-sd` before `set store file`, so the value is final here. */
    solidSyslogConfig.SdCount = BddTargetStoreSettings_NoSd() ? 1U : (sizeof(sdList) / sizeof(sdList[0]));
    solidSyslog = SolidSyslog_Create(&solidSyslogConfig);
    solidSyslogReady = true;
    SolidSyslogMutex_Unlock(lifecycleMutex);
    /* A store the library refused, as it does a block larger than the medium
     * holds, is the Null one: the harness is told, so that its scenario stops
     * here and does not run on with nothing stored. */
    return currentStore != SolidSyslogNullStore_Get();
}

/* The target's own block device where it supplies one, and otherwise one that
 * keeps each block in a file of the target's filesystem. */
static struct SolidSyslogBlockDevice* CreateStoreBlockDevice(void)
{
    struct SolidSyslogBlockDevice* device = NULL;
    if (g_config->CreateStoreBlockDevice != NULL)
    {
        device = g_config->CreateStoreBlockDevice();
    }
    else
    {
        storeFile = g_config->CreateStoreFile();
        device = SolidSyslogFileBlockDevice_Create(
            storeFile,
            BddTargetStoreSettings_PathPrefix(STORE_PATH_PREFIX),
            BddTargetStoreSettings_MaxBlockSize()
        );
    }
    return device;
}

/* Tears down whichever store is currently installed (the block store or null). */
static void DestroyCurrentStore(void)
{
    if (currentStoreIsFile)
    {
        SolidSyslogBlockStore_Destroy(currentStore);
        DestroyStoreBlockDevice();
        BddTargetSecurityPolicy_Destroy(currentPolicy);
        currentPolicy = NULL;
    }
    /* else: NullStore is shared and immutable - nothing to destroy. */
}

/* Where the blocks are files, the platform DestroyStoreFile hook's Close
 * flushes any buffered dir entry / file data through to the media. */
static void DestroyStoreBlockDevice(void)
{
    if (g_config->DestroyStoreBlockDevice != NULL)
    {
        g_config->DestroyStoreBlockDevice(storeBlockDevice);
    }
    else
    {
        SolidSyslogFileBlockDevice_Destroy(storeBlockDevice);
        g_config->DestroyStoreFile(storeFile);
    }
}

static void OnHalt(void* context)
{
    (void) context;
    if (BddTargetStoreSettings_HaltExit())
    {
        /* Ends the run with status 2 so the BDD harness sees it end
         * deterministically. Mirrors the Linux target's _exit(2). */
        BddTargetBoard_Exit(2);
    }
}

/* Stdout marker the behave harness watches for. The Linux equivalent writes a
 * host file unreachable from the QEMU guest; instead we print a line-anchored
 * token to the UART, which the captured-stdout reader in syslog_steps.py scans.
 * Fires on the Service thread's drain, so it goes the same way as a report. */
static void OnThresholdCrossed(void* context)
{
    (void) context;
    static const char MARKER[] = "[THRESHOLD-CROSSED]\r\n";
    WriteConsoleLine(MARKER, sizeof(MARKER) - 1U);
}

/* The harness's `blocks` command. The lifecycle mutex keeps the Service task's
 * drain, and any Dispose inside it, off the volume while the walk reads it. */
static void OnBlocks(void)
{
    SolidSyslogMutex_Lock(lifecycleMutex);
    struct SolidSyslogBlockDevice* device = currentStoreIsFile ? storeBlockDevice : SolidSyslogNullBlockDevice_Get();
    BddTargetBlockFiles_Print(stdout, device);
    SolidSyslogMutex_Unlock(lifecycleMutex);
}

/* Full teardown of every shared resource. Two entry points - `quit` (falls
 * through after BddTargetInteractive_Run returns) and `set shutdown 1` - both
 * route through here. The platform UnmountStore hook fires regardless so the
 * next session's mount finds STORE*.log directory entries up-to-date
 * (power_cycle_replay relies on this). The lifecycle mutex held across the
 * SolidSyslog + store destroy keeps Service from racing the teardown. The
 * platform's network teardown runs last, after the shared resources are
 * released. */
static void TeardownAll(void)
{
    SolidSyslogMutex_Lock(lifecycleMutex);
    serviceStopWaiter = BddTargetOsPrimitives_CurrentThread();
    solidSyslogTeardown = true;
    solidSyslogReady = false;
    SolidSyslog_Destroy(solidSyslog);
    solidSyslog = NULL;
    SolidSyslogOriginSd_Destroy(originSd);
    SolidSyslogTimeQualitySd_Destroy(timeQualitySd);
    SolidSyslogMetaSd_Destroy(metaSd);
    BddTargetOsPrimitives_DestroyAtomicCounter(atomicCounter);
    DestroyCurrentStore();
    g_config->UnmountStore();
    SolidSyslogMutex_Unlock(lifecycleMutex);

    /* Wait for Service to observe the teardown flag and exit itself
     * before the lifecycle mutex is destroyed under it. Bounded so a Service
     * task that never started (spawn failure -> NULL handle) cannot wedge
     * teardown. */
    bool serviceStopped = true;
    if (serviceTaskHandle != NULL)
    {
        serviceStopped = BddTargetOsPrimitives_WaitForNotify(SERVICE_STOP_TIMEOUT_MS);
    }
    serviceTaskHandle = NULL;

    SolidSyslogCircularBuffer_Destroy(buffer);
    BddTargetOsPrimitives_DestroyMutex(bufferMutex);
    /* A Service task that has not confirmed its exit may still take the
     * lifecycle mutex on its next iteration, before it sees solidSyslogTeardown
     * and exits, so the mutex is left alive for it. Destroying it would race
     * that Lock against the delete. The run ends straight after teardown, so
     * the slot is never needed again. */
    if (serviceStopped)
    {
        BddTargetOsPrimitives_DestroyMutex(lifecycleMutex);
        lifecycleMutex = NULL;
    }

    /* Platform sender + network adapters last. */
    g_config->TeardownNetwork();
}

void BddTargetRtosPipeline_InteractiveTask(void* argument)
{
    (void) argument;

    /* Installed before anything is created, so a Create-time report from the
       sender, a mutex, the buffer or a structured-data object is printed rather
       than dropped by the library's silent default handler. */
    SolidSyslog_SetErrorHandler(ErrorHandlerEx, NULL);

    /* Seed the destination host with the platform default before any `set host`,
       and start with the demo key available. */
    BddTargetMessageSettings_Reset(g_config->DefaultHost);
    BddTargetKey_Reset();
    BddTargetStoreSettings_Reset();

    /* Platform brings up its network and hands back a ready-to-use sender with
     * the default transport already selected. */
    struct SolidSyslogSender* sender = g_config->BuildSender();

    /* CircularBuffer drained by ServiceTask, with a mutex gating concurrent
     * producers. */
    bufferMutex = BddTargetOsPrimitives_CreateMutex(BDD_TARGET_MUTEX_BUFFER);
    buffer = SolidSyslogCircularBuffer_Create(
        bufferMutex,
        bufferRing,
        sizeof(bufferRing),
        BddTargetStoreSettings_GetDiscardPolicy,
        NULL
    );

    /* Lifecycle mutex created up front so the Service task can take it from its
     * very first iteration without a NULL check. */
    lifecycleMutex = BddTargetOsPrimitives_CreateMutex(BDD_TARGET_MUTEX_LIFECYCLE);

    /* Default store is NullStore - flipped to the file-backed BlockStore by
     * `set store file` via RebuildWithFileStore(). */
    currentStore = SolidSyslogNullStore_Get();
    currentStoreIsFile = false;

    atomicCounter = BddTargetOsPrimitives_CreateAtomicCounter();
    struct SolidSyslogMetaSdConfig metaConfig = {
        .Counter = atomicCounter,
        .GetSysUpTime = BddTargetOsPrimitives_GetSysUpTime,
        .GetLanguage = BddTargetLanguage_Get,
    };
    metaSd = SolidSyslogMetaSd_Create(&metaConfig);
    timeQualitySd = SolidSyslogTimeQualitySd_Create(GetTimeQuality);
    struct SolidSyslogOriginSdConfig originConfig = {
        .Software = "SolidSyslogBddTarget",
        .SwVersion = "0.7.0",
        .EnterpriseId = BDD_TARGET_ENTERPRISE_ID,
        .GetIpCount = BddTargetIps_Count,
        .GetIpAt = BddTargetIps_At,
    };
    originSd = SolidSyslogOriginSd_Create(&originConfig);
    sdList[0] = metaSd;
    sdList[1] = timeQualitySd;
    sdList[2] = originSd;

    solidSyslogConfig = (struct SolidSyslogConfig) {
        .Buffer = buffer,
        .Sender = sender,
        .Clock = BddTargetBoardClock_GetTimestamp,
        .GetHostname = g_config->GetHostname,
        .GetAppName = BddTargetMessageSettings_GetAppName,
        /* PROCID - RFC 5424 section 6.2.6 NILVALUE: no process model on these targets. */
        .GetProcessId = NULL,
        .Store = currentStore,
        .Sd = sdList,
        .SdCount = BddTargetStoreSettings_NoSd() ? 1U : (sizeof(sdList) / sizeof(sdList[0])),
        /* Asked on every pass, so `set no-reporting` reaches a logger over the
         * initial NullStore as well as one rebuilt over a file store. */
        .IsEventReportingOn = BddTargetStoreSettings_IsEventReportingOn,
    };
    solidSyslog = SolidSyslog_Create(&solidSyslogConfig);
    solidSyslogReady = true;

    BddTargetInteractive_Run(
        solidSyslog,
        BddTargetMessageSettings_Message(),
        stdin,
        BddTargetSwitchConfig_SetByName,
        OnSet,
        OnBlocks,
        NULL
    );

    /* Peak stack headroom report on `quit`. A Service task that never started
     * reports zero rather than being asked about. */
    const uint32_t interactiveHeadroom =
        BddTargetOsPrimitives_StackHeadroomBytes(BddTargetOsPrimitives_CurrentThread());
    const uint32_t serviceHeadroom = BddTargetOsPrimitives_StackHeadroomBytes(serviceTaskHandle);
    (void) printf(
        "[stack-hwm] interactive=%lu bytes service=%lu bytes\n",
        (unsigned long) interactiveHeadroom,
        (unsigned long) serviceHeadroom
    );

    TeardownAll();
    BddTargetOsPrimitives_ExitThread();
}

void BddTargetRtosPipeline_ServiceTask(void* argument)
{
    (void) argument;
    /* Self-register so the interactive task can report our stack HWM and bound
     * its teardown wait on a real "service stopped" signal. */
    serviceTaskHandle = BddTargetOsPrimitives_CurrentThread();

    /* Wait until the interactive task has finished initial Setup and created the
     * lifecycle mutex / SolidSyslog. After that the mutex is the source of
     * truth - Setup, RebuildWithFileStore, and Teardown all hold it across their
     * Destroy/Create transitions. */
    while ((lifecycleMutex == NULL) || !solidSyslogReady)
    {
        BddTargetOsPrimitives_Sleep(1);
    }
    for (;;)
    {
        SolidSyslogMutex_Lock(lifecycleMutex);
        if (solidSyslogTeardown)
        {
            /* Teardown set this flag inside the lifecycle critical section and is
             * now blocked waiting for us. Capture the waiter under the lock,
             * release, notify it, then self-delete before Teardown destroys the
             * mutex. */
            BddTargetThread waiter = serviceStopWaiter;
            SolidSyslogMutex_Unlock(lifecycleMutex);
            BddTargetOsPrimitives_Notify(waiter);
            BddTargetOsPrimitives_ExitThread();
        }
        if (solidSyslogReady)
        {
            SolidSyslog_Service(solidSyslog);
        }
        SolidSyslogMutex_Unlock(lifecycleMutex);
        BddTargetOsPrimitives_Sleep(1);
    }
}
