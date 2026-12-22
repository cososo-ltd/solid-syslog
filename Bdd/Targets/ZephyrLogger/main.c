/* The Zephyr BDD target whose logger the Zephyr pack creates.
 *
 * prj.conf is the wiring: the pack creates the logger, its senders and its
 * service thread before main() runs. What is left here is the harness's
 * console, with each `set` that changes the logger while it runs passed to
 * SolidSyslogZephyrLogger.h, and the timeQuality the pack asks the
 * application for.
 *
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetBoard.h"
#include "BddTargetBoardClock.h"
#include "BddTargetErrorText.h"
#include "BddTargetInteractive.h"
#include "BddTargetIsolatedCaller.h"
#include "BddTargetLoggerKey.h"
#include "BddTargetLoggerMedia.h"
#include "BddTargetLoggerTls.h"
#include "BddTargetLoggerVolume.h"
#include "BddTargetMessageSettings.h"

#include "SolidSyslog.h"
#include "SolidSyslogCaptureState.h"
#include "SolidSyslogError.h"
#include "SolidSyslogTimeQuality.h"
#include "SolidSyslogZephyrLogger.h"

#include <zephyr/kernel.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum
{
    REPORT_LINE_CAPACITY = 256
};

/* The service thread, which the pack defines. */
extern const k_tid_t SolidSyslogZephyrLoggerThread;

/* The harness's collector: a name where the board has a DNS server to ask,
 * otherwise an address. */
static const char DEFAULT_HOST[] = BDD_TARGET_COLLECTOR_HOST;

static void ReportError(void* context, const struct SolidSyslogErrorEvent* event);
static void OnSwitch(const char* name);
static bool OnSet(const char* name, const char* value);
static bool SetCapture(const char* value);
static unsigned long UnusedStackBytes(k_tid_t thread);

int main(void)
{
    BddTargetBoard_Init();
    SolidSyslog_SetErrorHandler(ReportError, NULL);
    BddTargetMessageSettings_Reset(DEFAULT_HOST);
    BddTargetLoggerTls_Register();
    SolidSyslogZephyrLogger_SetHost(DEFAULT_HOST);
    BddTargetLoggerVolume_Mount();
    BddTargetLoggerKey_Provision();
    BddTargetInteractive_Run(
        SolidSyslogZephyrLogger_Get(),
        BddTargetMessageSettings_Message(),
        stdin,
        OnSwitch,
        OnSet,
        NULL,
        NULL
    );
    (void) printf(
        "[stack-hwm] interactive=%lu bytes service=%lu bytes\n",
        UnusedStackBytes(k_current_get()),
        UnusedStackBytes(SolidSyslogZephyrLoggerThread)
    );
    SolidSyslogZephyrLogger_Destroy();
    BddTargetBoard_Exit(0);
    return 0;
}

/* The harness sets the clock from the machine it runs on, in UTC, and the
 * accuracy is not measured. */
void SolidSyslogZephyrLogger_GetTimeQuality(struct SolidSyslogTimeQuality* timeQuality)
{
    bool knowsTheTime = BddTargetBoardClock_IsSet();
    timeQuality->TzKnown = knowsTheTime;
    timeQuality->IsSynced = knowsTheTime;
    timeQuality->SyncAccuracyMicroseconds = SOLIDSYSLOG_SYNC_ACCURACY_OMIT;
}

/* The board's fault handler asks. This target has no isolated caller. */
bool BddTargetIsolatedCaller_IsAtFault(const char* reason)
{
    (void) reason;
    return false;
}

/* Runs on whichever thread reported, the service thread included, so it
 * leaves in one write() and never touches stdio. */
static void ReportError(void* context, const struct SolidSyslogErrorEvent* event)
{
    (void) context;
    const char* sourceName = (event->Source != NULL) ? event->Source->Name : "<unknown>";
    char line[REPORT_LINE_CAPACITY];
    int formatted = snprintf(
        line,
        sizeof(line),
        "[solidsyslog] severity=%d [%s cat=%u detail=%ld] %s %s\n",
        (int) event->Severity,
        sourceName,
        (unsigned) event->Category,
        (long) event->Detail,
        BddTargetErrorText_Category(event->Category),
        BddTargetErrorText_Detail(event)
    );
    if (formatted > 0)
    {
        size_t length = (size_t) formatted;
        if (length >= sizeof(line))
        {
            length = sizeof(line) - 1U;
            line[length - 1U] = '\n';
        }
        (void) write(STDOUT_FILENO, line, length);
    }
}

static void OnSwitch(const char* name)
{
    if (strcmp(name, "udp") == 0)
    {
        SolidSyslogZephyrLogger_SelectTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_UDP);
    }
    else if (strcmp(name, "tcp") == 0)
    {
        SolidSyslogZephyrLogger_SelectTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TCP);
    }
    else if ((strcmp(name, "tls") == 0) || (strcmp(name, "mtls") == 0))
    {
        /* Kconfig made the one TLS sender mutual or not. */
        SolidSyslogZephyrLogger_SelectTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_TLS);
    }
    else
    {
        (void) printf("switch: no transport named %s\n", name);
    }
}

static bool OnSet(const char* name, const char* value)
{
    bool ok = true;
    if (strcmp(name, "host") == 0)
    {
        SolidSyslogZephyrLogger_SetHost(value);
    }
    else if (strcmp(name, "transport") == 0)
    {
        OnSwitch(value);
    }
    else if (strcmp(name, "capture") == 0)
    {
        ok = SetCapture(value);
    }
    else if (strcmp(name, "time") == 0)
    {
        /* Seconds since the epoch, in UTC. */
        unsigned long seconds = 0U;
        ok = BddTargetMessageSettings_TryParseNumber(value, &seconds) && BddTargetBoardClock_Set((uint32_t) seconds);
    }
    else if ((strcmp(name, "store") == 0) && (strcmp(value, "wipe") == 0))
    {
        ok = BddTargetLoggerMedia_Wipe();
    }
    else if ((strcmp(name, "store") == 0) || (strcmp(name, "security-policy") == 0))
    {
        /* Kconfig chose both when the image was built. */
    }
    else if (strcmp(name, "errors-fatal") == 0)
    {
        /* No error ends this target. */
    }
    else
    {
        ok = BddTargetLoggerKey_SetByName(name, value) || BddTargetLoggerTls_SetByName(name, value) ||
             BddTargetMessageSettings_SetByName(name, value);
    }
    return ok;
}

static bool SetCapture(const char* value)
{
    bool ok = true;
    if (strcmp(value, "on") == 0)
    {
        SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
    }
    else if (strcmp(value, "off") == 0)
    {
        SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_OFF);
    }
    else if (strcmp(value, "undecided") == 0)
    {
        SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_UNDECIDED);
    }
    else
    {
        ok = false;
    }
    return ok;
}

static unsigned long UnusedStackBytes(k_tid_t thread)
{
    size_t unused = 0U;
    (void) k_thread_stack_space_get(thread, &unused);
    return (unsigned long) unused;
}
