#include "ZephyrTlsPeerInspectionFake.h"

#include <stdbool.h>
#include <stddef.h>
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
static bool inspectionFakeAnchorRegistered = true;
static const sec_tag_t* inspectionFakeTagsAskedAbout;
static size_t inspectionFakeTagCountAskedAbout;
static struct SolidSyslogZephyrTlsPeerInspection inspectionFakeAtWatch;
static bool inspectionFakePassed = true;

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
    inspectionFakeAnchorRegistered = true;
    inspectionFakeTagsAskedAbout = NULL;
    inspectionFakeTagCountAskedAbout = 0;
    inspectionFakeAtWatch = (struct SolidSyslogZephyrTlsPeerInspection) {0};
    inspectionFakePassed = true;
}

void ZephyrTlsPeerInspectionFake_SetAnchorRegistered(bool registered)
{
    inspectionFakeAnchorRegistered = registered;
}

const sec_tag_t* ZephyrTlsPeerInspectionFake_LastTagsAskedAbout(void)
{
    return inspectionFakeTagsAskedAbout;
}

size_t ZephyrTlsPeerInspectionFake_LastTagCountAskedAbout(void)
{
    return inspectionFakeTagCountAskedAbout;
}

bool SolidSyslogZephyrTlsPeerInspection_AnchorIsRegistered(const sec_tag_t* tags, size_t count)
{
    inspectionFakeTagsAskedAbout = tags;
    inspectionFakeTagCountAskedAbout = count;
    return inspectionFakeAnchorRegistered;
}

void ZephyrTlsPeerInspectionFake_SetPassed(bool passed)
{
    inspectionFakePassed = passed;
}

const struct SolidSyslogZephyrTlsPeerInspection* ZephyrTlsPeerInspectionFake_InspectionAtLastWatch(void)
{
    return &inspectionFakeAtWatch;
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
    inspectionFakeAtWatch = *inspection;
    inspection->Passed = inspectionFakePassed;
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
