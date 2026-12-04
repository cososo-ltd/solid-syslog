#include "ZephyrTlsRefusalFake.h"

#include <stdint.h>

#include "SolidSyslogTlsStreamErrors.h"
#include "SolidSyslogZephyrTlsRefusal.h"

static enum SolidSyslogTlsStreamErrors refusalFakeDetail = SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
static unsigned refusalFakeDetailCount;
static uint32_t refusalFakeVerdictAskedAbout;

void ZephyrTlsRefusalFake_Reset(void)
{
    refusalFakeDetail = SOLIDSYSLOG_TLS_STREAM_ERROR_HANDSHAKE_REJECTED;
    refusalFakeDetailCount = 0;
    refusalFakeVerdictAskedAbout = 0;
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
