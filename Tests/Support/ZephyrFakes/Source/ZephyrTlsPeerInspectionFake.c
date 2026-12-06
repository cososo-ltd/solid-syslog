#include "ZephyrTlsPeerInspectionFake.h"

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsPeerInspection.h"

/* The socket fake's, declared here so this file takes in none of the stand-in
 * socket headers. */
unsigned ZephyrSocketFake_ConnectCallCount(void);

static enum SolidSyslogTlsStreamErrors inspectionFakeDetail = SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
static unsigned inspectionFakeDetailCount;
static uint32_t inspectionFakeVerdictAskedAbout;
static int inspectionFakeWatchResult;
static uint32_t inspectionFakeVerdictFound;
static unsigned inspectionFakeWatchCount;
static int inspectionFakeWatchedSocket = -1;
static uint32_t inspectionFakeVerdictAtWatch;
static unsigned inspectionFakeConnectCountAtWatch;
static bool inspectionFakeAvailable = true;

void ZephyrTlsPeerInspectionFake_Reset(void)
{
    inspectionFakeDetail = SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
    inspectionFakeDetailCount = 0;
    inspectionFakeVerdictAskedAbout = 0;
    inspectionFakeWatchResult = 0;
    inspectionFakeVerdictFound = 0;
    inspectionFakeWatchCount = 0;
    inspectionFakeWatchedSocket = -1;
    inspectionFakeVerdictAtWatch = 0;
    inspectionFakeConnectCountAtWatch = 0;
    inspectionFakeAvailable = true;
}

void ZephyrTlsPeerInspectionFake_SetAvailable(bool available)
{
    inspectionFakeAvailable = available;
}

bool SolidSyslogZephyrTlsPeerInspection_IsAvailable(void)
{
    return inspectionFakeAvailable;
}

void ZephyrTlsPeerInspectionFake_SetWatchResult(int result)
{
    inspectionFakeWatchResult = result;
}

void ZephyrTlsPeerInspectionFake_SetVerdictFound(uint32_t verdict)
{
    inspectionFakeVerdictFound = verdict;
}

unsigned ZephyrTlsPeerInspectionFake_WatchCallCount(void)
{
    return inspectionFakeWatchCount;
}

int ZephyrTlsPeerInspectionFake_LastWatchedSocket(void)
{
    return inspectionFakeWatchedSocket;
}

uint32_t ZephyrTlsPeerInspectionFake_VerdictAtLastWatch(void)
{
    return inspectionFakeVerdictAtWatch;
}

unsigned ZephyrTlsPeerInspectionFake_ConnectCallsBeforeLastWatch(void)
{
    return inspectionFakeConnectCountAtWatch;
}

int SolidSyslogZephyrTlsPeerInspection_Watch(int fd, struct SolidSyslogZephyrTlsPeerInspection* inspection)
{
    inspectionFakeWatchCount++;
    inspectionFakeWatchedSocket = fd;
    inspectionFakeVerdictAtWatch = inspection->Found;
    inspectionFakeConnectCountAtWatch = ZephyrSocketFake_ConnectCallCount();
    inspection->Found = inspectionFakeVerdictFound;
    return inspectionFakeWatchResult;
}

void ZephyrTlsPeerInspectionFake_SetDetail(enum SolidSyslogTlsStreamErrors detail)
{
    inspectionFakeDetail = detail;
}

unsigned ZephyrTlsPeerInspectionFake_DetailCallCount(void)
{
    return inspectionFakeDetailCount;
}

uint32_t ZephyrTlsPeerInspectionFake_LastVerdictAskedAbout(void)
{
    return inspectionFakeVerdictAskedAbout;
}

enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsPeerInspection_Detail(
    const struct SolidSyslogZephyrTlsPeerInspection* inspection
)
{
    inspectionFakeDetailCount++;
    inspectionFakeVerdictAskedAbout = inspection->Found;
    return inspectionFakeDetail;
}
