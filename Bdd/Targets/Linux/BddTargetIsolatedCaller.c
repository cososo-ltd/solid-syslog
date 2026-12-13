#include "BddTargetIsolatedCaller.h"

#include "BddTargetCommandLine.h"
#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogPosixChannel.h"
#include "SolidSyslogPosixChannelReceiver.h"
#include "SolidSyslogPosixSleep.h"
#include "SolidSyslogSdElement.h"
#include "SolidSyslogSdValue.h"
#include "SolidSyslogStructuredDataDefinition.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

enum
{
    /* The caller's own arguments, ahead of the ones this process was given:
     * the marker, the request and the socket's path. */
    CALLER_ARGUMENT_COUNT = 3,
    OWN_ARGUMENTS_MAX = 60,
    /* Both sets of arguments, and the NULL that ends them. */
    CALLER_ARGV_SIZE = OWN_ARGUMENTS_MAX + CALLER_ARGUMENT_COUNT + 1,
    EXEC_FAILED_STATUS = 127,
    CALLER_ENTERPRISE_NUMBER = 32473,
    TAKE_ATTEMPTS = 2000,
    TAKE_INTERVAL_MILLISECONDS = 1,
    /* A flood is a burst the socket cannot hold, then requests slow enough
     * to be taken, so that one arrives after the losses with their count.
     * The receiver is serviced slowly meanwhile, so the burst overruns it. */
    FLOOD_BURST = 100,
    FLOOD_TRICKLE = 20,
    FLOOD_TRICKLE_INTERVAL_MILLISECONDS = 20,
    FLOOD_TAKE_INTERVAL_MILLISECONDS = 5
};

static const char* const CALLER_MARKER = "--isolated-caller";
static const char* const OWN_IMAGE = "/proc/self/exe";

static bool IsKnown(const char* request);
static inline bool IsFlood(const char* request);
static int RunCallerProcess(
    char* const callerArgv[],
    struct SolidSyslogPosixChannelReceiver* receiver,
    bool takeWhileItRuns
);
static bool TakeRequest(struct SolidSyslogPosixChannelReceiver* receiver);
static void TakeAllWaiting(struct SolidSyslogPosixChannelReceiver* receiver);
static void LogFlood(struct SolidSyslogChannel* channel, const struct SolidSyslogMessage* message);
static void WriteAppName(struct SolidSyslogHeaderField* field, void* context);
static void WriteProcessId(struct SolidSyslogHeaderField* field, void* context);
static void FormatCallerSd(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element);

static struct SolidSyslogStructuredData callerSd = {FormatCallerSd};

bool BddTargetIsolatedCaller_Run(
    struct SolidSyslogPosixChannelReceiver* receiver,
    const char* socketPath,
    const char* request,
    int argc,
    char* argv[]
)
{
    bool known = IsKnown(request);
    if (known)
    {
        int status = -1;
        if (argc <= OWN_ARGUMENTS_MAX)
        {
            /* The caller is given this process's own arguments after its
             * own, which is where it reads the message from. */
            char* callerArgv[CALLER_ARGV_SIZE] = {argv[0], (char*) CALLER_MARKER, (char*) request, (char*) socketPath};
            for (int i = 1; i < argc; i++)
            {
                callerArgv[i + CALLER_ARGUMENT_COUNT] = argv[i];
            }
            status = RunCallerProcess(callerArgv, receiver, IsFlood(request));
        }
        if (status != 0)
        {
            (void) printf("[isolated] failed: the caller exited with status %d\n", status);
        }
        else if (IsFlood(request))
        {
            TakeAllWaiting(receiver);
            (void) printf("[isolated] returned sent=%d\n", FLOOD_BURST + FLOOD_TRICKLE);
        }
        else if (!TakeRequest(receiver))
        {
            (void) printf("[isolated] failed: no request reached the receiver\n");
        }
        else
        {
            (void) printf("[isolated] returned\n");
        }
    }
    return known;
}

static bool IsKnown(const char* request)
{
    return (strcmp(request, "send") == 0) || (strcmp(request, "send-custom") == 0) || IsFlood(request);
}

static inline bool IsFlood(const char* request)
{
    return strcmp(request, "flood") == 0;
}

/* The caller is this program started again, so that it begins with none of
 * this process's memory. */
static int RunCallerProcess(
    char* const callerArgv[],
    struct SolidSyslogPosixChannelReceiver* receiver,
    bool takeWhileItRuns
)
{
    int status = -1;
    (void) fflush(stdout);
    pid_t child = fork();
    if (child == 0)
    {
        (void) execv(OWN_IMAGE, callerArgv);
        _exit(EXEC_FAILED_STATUS);
    }
    int waited = 0;
    pid_t ended = (child > 0) ? 0 : child;
    while (ended == 0)
    {
        ended = waitpid(child, &waited, takeWhileItRuns ? WNOHANG : 0);
        if (ended == 0)
        {
            (void) SolidSyslogPosixChannelReceiver_Service(receiver);
            SolidSyslogPosix_Sleep(FLOOD_TAKE_INTERVAL_MILLISECONDS);
        }
    }
    if ((child > 0) && (ended == child) && WIFEXITED(waited))
    {
        status = WEXITSTATUS(waited);
    }
    return status;
}

/* The record is made here, on the task that ran the caller, so that it is in
 * the logger's sequence before the prompt returns. */
static bool TakeRequest(struct SolidSyslogPosixChannelReceiver* receiver)
{
    bool taken = false;
    for (int attempt = 0; (attempt < TAKE_ATTEMPTS) && !taken; attempt++)
    {
        taken = SolidSyslogPosixChannelReceiver_Service(receiver);
        if (!taken)
        {
            SolidSyslogPosix_Sleep(TAKE_INTERVAL_MILLISECONDS);
        }
    }
    return taken;
}

static void TakeAllWaiting(struct SolidSyslogPosixChannelReceiver* receiver)
{
    while (SolidSyslogPosixChannelReceiver_Service(receiver))
    {
    }
}

bool BddTargetIsolatedCaller_IsCaller(int argc, const char* firstArgument)
{
    return (argc > CALLER_ARGUMENT_COUNT) && (strcmp(firstArgument, CALLER_MARKER) == 0);
}

int BddTargetIsolatedCaller_Main(int argc, char* argv[])
{
    const char* request = argv[2];
    const char* socketPath = argv[3];
    struct BddTargetOptions options;
    int status = 1;

    /* The socket's path stands where the parse expects a program's name. */
    if (BddTargetCommandLine_Parse(argc - CALLER_ARGUMENT_COUNT, &argv[CALLER_ARGUMENT_COUNT], &options) == 0)
    {
        struct SolidSyslogPosixChannelConfig config = {
            .SocketPath = socketPath,
            .GetAppName = WriteAppName,
            .GetProcessId = WriteProcessId,
        };
        struct SolidSyslogChannel* channel = SolidSyslogPosixChannel_Create(&config);
        struct SolidSyslogMessage message = {
            .Facility = options.Facility,
            .Severity = options.Severity,
            .MessageId = options.MessageId,
            .Msg = options.Msg,
        };
        if (strcmp(request, "send-custom") == 0)
        {
            struct SolidSyslogStructuredData* sd[] = {&callerSd};
            SolidSyslogChannel_LogWithSd(channel, &message, sd, 1U);
        }
        else if (IsFlood(request))
        {
            LogFlood(channel, &message);
        }
        else
        {
            SolidSyslogChannel_Log(channel, &message);
        }
        SolidSyslogPosixChannel_Destroy(channel);
        status = 0;
    }

    return status;
}

static void LogFlood(struct SolidSyslogChannel* channel, const struct SolidSyslogMessage* message)
{
    for (int i = 0; i < FLOOD_BURST; i++)
    {
        SolidSyslogChannel_Log(channel, message);
    }
    for (int i = 0; i < FLOOD_TRICKLE; i++)
    {
        SolidSyslogPosix_Sleep(FLOOD_TRICKLE_INTERVAL_MILLISECONDS);
        SolidSyslogChannel_Log(channel, message);
    }
}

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

static void FormatCallerSd(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element)
{
    (void) base;
    SolidSyslogSdElement_Begin(element, "caller", CALLER_ENTERPRISE_NUMBER);
    SolidSyslogSdValue_String(SolidSyslogSdElement_Param(element, "detail"), "From the isolated caller");
    SolidSyslogSdElement_End(element);
}
