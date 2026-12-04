#include "ZephyrTlsRefusalFake.h"

#include <stdint.h>

#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsRefusal.h"

/* The socket fake's, declared here so this file takes in none of the stand-in
 * socket headers. */
unsigned ZephyrSocketFake_ConnectCallCount(void);

static enum SolidSyslogTlsStreamErrors refusalFakeDetail = SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
static unsigned refusalFakeDetailCount;
static uint32_t refusalFakeVerdictAskedAbout;
static int refusalFakeWatchResult;
static uint32_t refusalFakeVerdictFound;
static unsigned refusalFakeWatchCount;
static int refusalFakeWatchedSocket = -1;
static uint32_t refusalFakeVerdictAtWatch;
static unsigned refusalFakeConnectCountAtWatch;

void ZephyrTlsRefusalFake_Reset(void)
{
    refusalFakeDetail = SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
    refusalFakeDetailCount = 0;
    refusalFakeVerdictAskedAbout = 0;
    refusalFakeWatchResult = 0;
    refusalFakeVerdictFound = 0;
    refusalFakeWatchCount = 0;
    refusalFakeWatchedSocket = -1;
    refusalFakeVerdictAtWatch = 0;
    refusalFakeConnectCountAtWatch = 0;
}

void ZephyrTlsRefusalFake_SetWatchResult(int result)
{
    refusalFakeWatchResult = result;
}

void ZephyrTlsRefusalFake_SetVerdictFound(uint32_t verdict)
{
    refusalFakeVerdictFound = verdict;
}

unsigned ZephyrTlsRefusalFake_WatchCallCount(void)
{
    return refusalFakeWatchCount;
}

int ZephyrTlsRefusalFake_LastWatchedSocket(void)
{
    return refusalFakeWatchedSocket;
}

uint32_t ZephyrTlsRefusalFake_VerdictAtLastWatch(void)
{
    return refusalFakeVerdictAtWatch;
}

unsigned ZephyrTlsRefusalFake_ConnectCallsBeforeLastWatch(void)
{
    return refusalFakeConnectCountAtWatch;
}

int SolidSyslogZephyrTlsRefusal_Watch(int fd, uint32_t* verdict)
{
    refusalFakeWatchCount++;
    refusalFakeWatchedSocket = fd;
    refusalFakeVerdictAtWatch = *verdict;
    refusalFakeConnectCountAtWatch = ZephyrSocketFake_ConnectCallCount();
    *verdict = refusalFakeVerdictFound;
    return refusalFakeWatchResult;
}

void ZephyrTlsRefusalFake_SetDetail(enum SolidSyslogTlsStreamErrors detail)
{
    refusalFakeDetail = detail;
}

unsigned ZephyrTlsRefusalFake_DetailCallCount(void)
{
    return refusalFakeDetailCount;
}

uint32_t ZephyrTlsRefusalFake_LastVerdictAskedAbout(void)
{
    return refusalFakeVerdictAskedAbout;
}

enum SolidSyslogTlsStreamErrors SolidSyslogZephyrTlsRefusal_Detail(uint32_t verdict)
{
    refusalFakeDetailCount++;
    refusalFakeVerdictAskedAbout = verdict;
    return refusalFakeDetail;
}
