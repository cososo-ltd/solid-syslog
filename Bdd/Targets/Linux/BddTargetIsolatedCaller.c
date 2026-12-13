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
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

enum
{
    /* The caller's own arguments, ahead of the ones this process was given:
     * the marker, the request and the socket's path. */
    CALLER_ARGUMENT_COUNT = 3,
    CALLER_ENTERPRISE_NUMBER = 32473,
    TAKE_ATTEMPTS = 2000,
    TAKE_INTERVAL_MILLISECONDS = 1
};

static const char* const CALLER_MARKER = "--isolated-caller";
static const char* const OWN_IMAGE = "/proc/self/exe";

static bool IsKnown(const char* request);
static int RunCallerProcess(const char* socketPath, const char* request, int argc, char* argv[]);
static bool TakeRequest(struct SolidSyslogPosixChannelReceiver* receiver);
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
        int status = RunCallerProcess(socketPath, request, argc, argv);
        if (status != 0)
        {
            (void) printf("[isolated] failed: the caller exited with status %d\n", status);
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
    return (strcmp(request, "send") == 0) || (strcmp(request, "send-custom") == 0);
}

/* The caller is this program started again, so that it begins with none of
 * this process's memory. It is given this process's own arguments after its
 * own, which is where it reads the message from. */
static int RunCallerProcess(const char* socketPath, const char* request, int argc, char* argv[])
{
    int status = -1;
    size_t count = (size_t) argc + (size_t) CALLER_ARGUMENT_COUNT;
    char** callerArgv = calloc(count + 1U, sizeof(char*));
    if (callerArgv != NULL)
    {
        callerArgv[0] = argv[0];
        callerArgv[1] = (char*) CALLER_MARKER;
        callerArgv[2] = (char*) request;
        callerArgv[3] = (char*) socketPath;
        for (int i = 1; i < argc; i++)
        {
            callerArgv[(size_t) i + (size_t) CALLER_ARGUMENT_COUNT] = argv[i];
        }
        (void) fflush(stdout);
        pid_t child = fork();
        if (child == 0)
        {
            (void) execv(OWN_IMAGE, callerArgv);
            _exit(127);
        }
        int waited = 0;
        if ((child > 0) && (waitpid(child, &waited, 0) == child) && WIFEXITED(waited))
        {
            status = WEXITSTATUS(waited);
        }
        free(callerArgv);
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

bool BddTargetIsolatedCaller_IsCaller(int argc, char* argv[])
{
    return (argc > CALLER_ARGUMENT_COUNT) && (strcmp(argv[1], CALLER_MARKER) == 0);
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
        else
        {
            SolidSyslogChannel_Log(channel, &message);
        }
        SolidSyslogPosixChannel_Destroy(channel);
        status = 0;
    }

    return status;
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
