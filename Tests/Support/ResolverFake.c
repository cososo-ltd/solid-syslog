#include "ResolverFake.h"

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogResolverDefinition.h"

static int resolveCallCount;
static enum SolidSyslogAddressChoice lastChoice;
static bool fails;

static bool Resolve(
    struct SolidSyslogResolver* base,
    enum SolidSyslogTransport transport,
    const char* host,
    uint16_t port,
    enum SolidSyslogAddressChoice choice,
    struct SolidSyslogAddress* result
)
{
    (void) base;
    (void) transport;
    (void) host;
    (void) port;
    (void) result;
    resolveCallCount++;
    lastChoice = choice;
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
    lastChoice = SOLIDSYSLOG_ADDRESS_CHOICE_FIRST;
    fails = false;
}

int ResolverFake_ResolveCallCount(void)
{
    return resolveCallCount;
}

enum SolidSyslogAddressChoice ResolverFake_LastChoice(void)
{
    return lastChoice;
}

void ResolverFake_SetFails(bool value)
{
    fails = value;
}
