/* The isolated caller where the build has no user mode - see
 * BddTargetIsolatedCaller.h.
 *
 * Nothing is isolated here. The caller is the thread that asks, and the
 * channel calls the logger directly, which is what a channel does in such a
 * build. Only `send` is met: the others show what the kernel's separation
 * does, and there is none.
 *
 * Target build only, so not host-tested. */
#include "BddTargetIsolatedCaller.h"

#include "SolidSyslog.h"
#include "SolidSyslogChannel.h"
#include "SolidSyslogHeaderField.h"
#include "SolidSyslogZephyrChannel.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static void WriteAppName(struct SolidSyslogHeaderField* field, void* context);

bool BddTargetIsolatedCaller_Run(
    struct SolidSyslog* logger,
    const struct SolidSyslogMessage* message,
    const char* request
)
{
    bool known = (strcmp(request, "send") == 0);
    if (known)
    {
        struct SolidSyslogZephyrChannelConfig config = {
            .Logger = logger,
            .GetAppName = WriteAppName,
        };
        struct SolidSyslogChannel* channel = SolidSyslogZephyrChannel_Create(&config);
        SolidSyslogChannel_Log(channel, message);
        SolidSyslogZephyrChannel_Destroy(channel);
        (void) printf("[isolated] returned\n");
    }
    return known;
}

static void WriteAppName(struct SolidSyslogHeaderField* field, void* context)
{
    (void) context;
    static const char NAME[] = "IsolatedCaller";
    SolidSyslogHeaderField_PrintUsAscii(field, NAME, sizeof(NAME) - 1U);
}

bool BddTargetIsolatedCaller_IsAtFault(const char* reason)
{
    (void) reason;
    return false;
}
