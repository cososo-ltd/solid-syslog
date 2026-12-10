/* The isolated caller where the build has user mode - see
 * BddTargetIsolatedCaller.h.
 *
 * Everything the caller touches is in callerPartition or on its own stack:
 * the kernel ends a user thread that reads anything else. The message is
 * copied in before the thread starts, since the target's own is the kernel's.
 *
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetIsolatedCaller.h"

#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogRequest.h"
#include "SolidSyslogSdElement.h"
#include "SolidSyslogSdValue.h"
#include "SolidSyslogStructuredDataDefinition.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrChannel.h"

#include <zephyr/app_memory/app_memdomain.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/libc-hooks.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum
{
    /* The caller formats its structured data on its own stack, in room for
     * the longest message. */
    CALLER_STACK_BYTES = SOLIDSYSLOG_MAX_MESSAGE_SIZE + 4096,
    CALLER_PRIORITY = K_LOWEST_APPLICATION_THREAD_PRIO,
    /* IANA's enterprise number for examples. */
    CALLER_ENTERPRISE_NUMBER = 32473,
    MESSAGE_ID_CAPACITY = 33
};

enum CallerRequest
{
    CALLER_SEND,
    CALLER_SEND_CUSTOM,
    CALLER_BAD_MEMORY,
    CALLER_REQUEST_COUNT
};

static const char* const REQUEST_NAMES[CALLER_REQUEST_COUNT] = {
    [CALLER_SEND] = "send",
    [CALLER_SEND_CUSTOM] = "send-custom",
    [CALLER_BAD_MEMORY] = "bad-memory",
};

static void CopyMessage(const struct SolidSyslogMessage* message);
static void CopyText(char* destination, size_t capacity, const char* source);
static bool RunCaller(struct SolidSyslog* logger, enum CallerRequest request);
static void WriteAppName(struct SolidSyslogHeaderField* field, void* context);
static void WriteProcessId(struct SolidSyslogHeaderField* field, void* context);
static void CallerEntry(void* request, void* unused1, void* unused2);
static void FormatCallerSd(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element);
static void AskWithMemoryNotTheCallers(void);

K_APPMEM_PARTITION_DEFINE(callerPartition);

K_APP_BMEM(callerPartition) static struct SolidSyslogChannel* callerChannel;
K_APP_BMEM(callerPartition) static struct SolidSyslogMessage callerMessage;
K_APP_BMEM(callerPartition) static char callerMessageId[MESSAGE_ID_CAPACITY];
K_APP_BMEM(callerPartition) static char callerMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
K_APP_DMEM(callerPartition) static struct SolidSyslogStructuredData callerSd = {FormatCallerSd};

/* The kernel's, as everything outside a partition is. */
static uint8_t notTheCallers[16];

static K_THREAD_STACK_DEFINE(callerStack, CALLER_STACK_BYTES);
static struct k_thread callerThread;
static struct k_mem_domain callerDomain;
static bool callerDomainIsReady;
static volatile bool callerRunning;
static const char* volatile endedByKernel;

bool BddTargetIsolatedCaller_Run(
    struct SolidSyslog* logger,
    const struct SolidSyslogMessage* message,
    const char* request
)
{
    bool known = false;
    for (size_t i = 0; i < (size_t) CALLER_REQUEST_COUNT; i++)
    {
        if (strcmp(request, REQUEST_NAMES[i]) == 0)
        {
            CopyMessage(message);
            known = RunCaller(logger, (enum CallerRequest) i);
        }
    }
    return known;
}

bool BddTargetIsolatedCaller_IsAtFault(const char* reason)
{
    /* Asked of the scheduler: k_current_get() reads the thread's own storage,
     * which a thread at fault may not have. */
    bool isAtFault = callerRunning && (k_sched_current_thread_query() == &callerThread);
    if (isAtFault)
    {
        endedByKernel = reason;
    }
    return isAtFault;
}

static void CopyMessage(const struct SolidSyslogMessage* message)
{
    CopyText(callerMessageId, sizeof(callerMessageId), message->MessageId);
    CopyText(callerMsg, sizeof(callerMsg), message->Msg);
    callerMessage.Facility = message->Facility;
    callerMessage.Severity = message->Severity;
    callerMessage.MessageId = (message->MessageId != NULL) ? callerMessageId : NULL;
    callerMessage.Msg = (message->Msg != NULL) ? callerMsg : NULL;
}

static void CopyText(char* destination, size_t capacity, const char* source)
{
    size_t length = 0U;
    if (source != NULL)
    {
        length = strlen(source);
        if (length >= capacity)
        {
            length = capacity - 1U;
        }
        (void) memcpy(destination, source, length);
    }
    destination[length] = '\0';
}

/* The channel is made here, in supervisor mode, and the thread that uses it
 * starts in user mode with only its domain. */
static bool RunCaller(struct SolidSyslog* logger, enum CallerRequest request)
{
    if (!callerDomainIsReady)
    {
        /* The C library's is where Zephyr keeps what every thread reads as
         * it starts. */
        struct k_mem_partition* partitions[] = {
            &SolidSyslogZephyrChannelPartition,
            &callerPartition,
            &z_libc_partition,
        };
        callerDomainIsReady = (k_mem_domain_init(&callerDomain, ARRAY_SIZE(partitions), partitions) == 0);
    }
    if (callerDomainIsReady)
    {
        struct SolidSyslogZephyrChannelConfig config = {
            .Logger = logger,
            .GetAppName = WriteAppName,
            .GetProcessId = WriteProcessId,
        };
        callerChannel = SolidSyslogZephyrChannel_Create(&config);
        endedByKernel = NULL;
        k_tid_t thread = k_thread_create(
            &callerThread,
            callerStack,
            K_THREAD_STACK_SIZEOF(callerStack),
            CallerEntry,
            (void*) (uintptr_t) request,
            NULL,
            NULL,
            CALLER_PRIORITY,
            K_USER,
            K_FOREVER
        );
        (void) k_thread_name_set(thread, "isolated");
        (void) k_mem_domain_add_thread(&callerDomain, thread);
        callerRunning = true;
        k_thread_start(thread);
        (void) k_thread_join(thread, K_FOREVER);
        callerRunning = false;
        SolidSyslogZephyrChannel_Destroy(callerChannel);
        const char* reason = endedByKernel;
        if (reason != NULL)
        {
            (void) printf("[isolated] ended by the kernel: %s\n", reason);
        }
        else
        {
            (void) printf("[isolated] returned\n");
        }
    }
    return callerDomainIsReady;
}

/* The caller's identity. Both run in user mode, on the caller's thread. */
static void WriteAppName(struct SolidSyslogHeaderField* field, void* context)
{
    (void) context;
    static const char NAME[] = "IsolatedCaller";
    SolidSyslogHeaderField_PrintUsAscii(field, NAME, sizeof(NAME) - 1U);
}

static void WriteProcessId(struct SolidSyslogHeaderField* field, void* context)
{
    (void) context;
    static const char ID[] = "caller-1";
    SolidSyslogHeaderField_PrintUsAscii(field, ID, sizeof(ID) - 1U);
}

/* In user mode from its first instruction. */
static void CallerEntry(void* request, void* unused1, void* unused2)
{
    (void) unused1;
    (void) unused2;
    switch ((enum CallerRequest) (uintptr_t) request)
    {
        case CALLER_SEND:
            SolidSyslogChannel_Log(callerChannel, &callerMessage);
            break;
        case CALLER_SEND_CUSTOM:
        {
            struct SolidSyslogStructuredData* sd[] = {&callerSd};
            SolidSyslogChannel_LogWithSd(callerChannel, &callerMessage, sd, 1U);
            break;
        }
        default:
            AskWithMemoryNotTheCallers();
            break;
    }
}

static void FormatCallerSd(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element)
{
    (void) base;
    SolidSyslogSdElement_Begin(element, "caller", CALLER_ENTERPRISE_NUMBER);
    SolidSyslogSdValue_String(SolidSyslogSdElement_Param(element, "detail"), "From the isolated caller");
    SolidSyslogSdElement_End(element);
}

/* A request built by hand, as hostile or broken code would build one: the
 * library's own caller side never points a text at memory it cannot read. */
static void AskWithMemoryNotTheCallers(void)
{
    struct SolidSyslogRequest request = {
        .Facility = callerMessage.Facility,
        .Severity = callerMessage.Severity,
        .Msg = {(const char*) notTheCallers, sizeof(notTheCallers)},
    };
    callerChannel->Submit(callerChannel, &request);
}
