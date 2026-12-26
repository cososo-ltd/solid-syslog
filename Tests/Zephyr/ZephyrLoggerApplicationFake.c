#include "ZephyrLoggerApplicationFake.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "SolidSyslogZephyrLogger.h"

static struct SolidSyslogZephyrLoggerCollector applicationFakeDecided;
static bool applicationFakeDecidesTransport;
static uint32_t applicationFakeVersion;
static struct SolidSyslogZephyrLoggerCollector applicationFakeAsGiven;
static unsigned applicationFakeGetCollectorCalls;
static unsigned applicationFakeGetCollectorVersionCalls;

static void Keep(char* field, const char* text);

void ZephyrLoggerApplicationFake_Reset(void)
{
    (void) memset(&applicationFakeDecided, 0, sizeof(applicationFakeDecided));
    (void) memset(&applicationFakeAsGiven, 0, sizeof(applicationFakeAsGiven));
    applicationFakeDecidesTransport = false;
    applicationFakeGetCollectorCalls = 0U;
    applicationFakeGetCollectorVersionCalls = 0U;
    applicationFakeVersion++;
}

void ZephyrLoggerApplicationFake_SetHost(const char* host)
{
    Keep(applicationFakeDecided.Host, host);
    applicationFakeVersion++;
}

static void Keep(char* field, const char* text)
{
    size_t length = strlen(text);
    (void) memset(field, 0, sizeof(applicationFakeDecided.Host));
    (void) memcpy(field, text, length);
}

void ZephyrLoggerApplicationFake_SetPort(uint16_t port)
{
    applicationFakeDecided.Port = port;
    applicationFakeVersion++;
}

void ZephyrLoggerApplicationFake_SetTransport(enum SolidSyslogZephyrLoggerTransport transport)
{
    applicationFakeDecided.Transport = transport;
    applicationFakeDecidesTransport = true;
    applicationFakeVersion++;
}

void ZephyrLoggerApplicationFake_SetTlsPeerName(const char* name)
{
    Keep(applicationFakeDecided.TlsPeerName, name);
    applicationFakeVersion++;
}

void ZephyrLoggerApplicationFake_FillHost(char byte)
{
    (void) memset(applicationFakeDecided.Host, byte, sizeof(applicationFakeDecided.Host));
    applicationFakeVersion++;
}

void ZephyrLoggerApplicationFake_FillTlsPeerName(char byte)
{
    (void) memset(applicationFakeDecided.TlsPeerName, byte, sizeof(applicationFakeDecided.TlsPeerName));
    applicationFakeVersion++;
}

void ZephyrLoggerApplicationFake_SetHostAtTheSameVersion(const char* host)
{
    Keep(applicationFakeDecided.Host, host);
}

const struct SolidSyslogZephyrLoggerCollector* ZephyrLoggerApplicationFake_CollectorAsGiven(void)
{
    return &applicationFakeAsGiven;
}

unsigned ZephyrLoggerApplicationFake_GetCollectorCallCount(void)
{
    return applicationFakeGetCollectorCalls;
}

unsigned ZephyrLoggerApplicationFake_GetCollectorVersionCallCount(void)
{
    return applicationFakeGetCollectorVersionCalls;
}

void SolidSyslogZephyrLogger_GetCollector(struct SolidSyslogZephyrLoggerCollector* collector)
{
    applicationFakeGetCollectorCalls++;
    applicationFakeAsGiven = *collector;
    (void) memcpy(collector->Host, applicationFakeDecided.Host, sizeof(collector->Host));
    (void) memcpy(collector->TlsPeerName, applicationFakeDecided.TlsPeerName, sizeof(collector->TlsPeerName));
    collector->Port = applicationFakeDecided.Port;
    if (applicationFakeDecidesTransport)
    {
        collector->Transport = applicationFakeDecided.Transport;
    }
}

uint32_t SolidSyslogZephyrLogger_GetCollectorVersion(void)
{
    applicationFakeGetCollectorVersionCalls++;
    return applicationFakeVersion;
}
