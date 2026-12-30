#include "ResolverFake.h"

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogResolverDefinition.h"

static int resolveCallCount;
static uint8_t lastPosition;
static bool fails;

static bool Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    uint8_t position,
    struct SolidSyslogAddress* result
)
{
    (void) base;
    (void) transport;
    (void) host;
    (void) port;
    (void) result;
    resolveCallCount++;
    lastPosition = position;
    return !fails;
}

struct SolidSyslogResolver* ResolverFake_Get(void)
{
    static struct SolidSyslogResolver instance = {Resolve};
    return &instance;
}

void ResolverFake_Reset(void)
{
    resolveCallCount = 0;
    lastPosition = 0;
    fails = false;
}

int ResolverFake_ResolveCallCount(void)
{
    return resolveCallCount;
}

uint8_t ResolverFake_LastPosition(void)
{
    return lastPosition;
}

void ResolverFake_SetFails(bool value)
{
    fails = value;
}
