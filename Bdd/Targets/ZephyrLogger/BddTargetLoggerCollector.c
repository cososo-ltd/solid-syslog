/* The collector the application answers the logger with.
 *
 * The console's thread changes it and the logger's service thread reads it,
 * so both do so under one lock, and the version moves once a change is in
 * place.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerCollector.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <stddef.h>
#include <string.h>

#include "BddTargetMessageSettings.h"
#include "SolidSyslogEndpoint.h"

/* The harness's collector: a name where the board has a DNS server to ask,
 * otherwise an address. It is there from the start, so whenever the logger
 * first asks it has an answer. */
static char host[SOLIDSYSLOG_MAX_HOST_SIZE] = BDD_TARGET_COLLECTOR_HOST;
/* 0 leaves the port to Kconfig. */
static uint16_t port;
static uint16_t tlsPort;
static char tlsPeerName[SOLIDSYSLOG_MAX_HOST_SIZE];
static enum SolidSyslogZephyrLoggerTransport transport;
static bool transportIsChosen;

static K_MUTEX_DEFINE(collectorLock);
static atomic_t version = ATOMIC_INIT(0);

static bool SetHost(const char* value);
static bool SetPort(const char* value);
static bool SetHostAndPort(const char* value);
static bool TryParsePort(const char* value, uint16_t* parsed);
static void Lock(void);
static void UnlockChanged(void);

void SolidSyslogZephyrLogger_GetCollector(struct SolidSyslogZephyrLoggerCollector* collector)
{
    Lock();
    (void) memcpy(collector->Host, host, sizeof(collector->Host));
    (void) memcpy(collector->TlsPeerName, tlsPeerName, sizeof(collector->TlsPeerName));
    if (transportIsChosen)
    {
        collector->Transport = transport;
    }
    collector->Port = (collector->Transport == SOLIDSYSLOG_ZEPHYR_LOGGER_TRANSPORT_TLS) ? tlsPort : port;
    (void) k_mutex_unlock(&collectorLock);
}

uint32_t SolidSyslogZephyrLogger_GetCollectorVersion(void)
{
    return (uint32_t) atomic_get(&version);
}

bool BddTargetLoggerCollector_SetByName(const char* name, const char* value)
{
    bool applied = false;
    if (strcmp(name, "host") == 0)
    {
        applied = SetHost(value);
    }
    else if (strcmp(name, "port") == 0)
    {
        applied = SetPort(value);
    }
    else if (strcmp(name, "collector") == 0)
    {
        applied = SetHostAndPort(value);
    }
    else
    {
        /* Not a setting of the collector's. */
    }
    return applied;
}

static bool SetHost(const char* value)
{
    size_t length = strlen(value);
    bool fits = length < sizeof(host);
    if (fits)
    {
        Lock();
        (void) memcpy(host, value, length + 1U);
        UnlockChanged();
    }
    return fits;
}

static bool SetPort(const char* value)
{
    uint16_t parsed = 0U;
    bool isPort = TryParsePort(value, &parsed);
    if (isPort)
    {
        Lock();
        port = parsed;
        UnlockChanged();
    }
    return isPort;
}

/* HOST:PORT, taken whole or not at all, and the version moves once. */
static bool SetHostAndPort(const char* value)
{
    const char* colon = strrchr(value, ':');
    size_t hostLength = (colon != NULL) ? (size_t) (colon - value) : 0U;
    uint16_t parsed = 0U;
    bool applied = (colon != NULL) && (hostLength < sizeof(host)) && TryParsePort(colon + 1, &parsed);
    if (applied)
    {
        Lock();
        (void) memcpy(host, value, hostLength);
        host[hostLength] = '\0';
        port = parsed;
        UnlockChanged();
    }
    return applied;
}

static bool TryParsePort(const char* value, uint16_t* parsed)
{
    unsigned long number = 0U;
    bool isPort = BddTargetMessageSettings_TryParseNumber(value, &number) && (number > 0U) && (number <= UINT16_MAX);
    if (isPort)
    {
        *parsed = (uint16_t) number;
    }
    return isPort;
}

void BddTargetLoggerCollector_SelectTransport(enum SolidSyslogZephyrLoggerTransport selected)
{
    Lock();
    transport = selected;
    transportIsChosen = true;
    UnlockChanged();
}

void BddTargetLoggerCollector_SetTlsPort(uint16_t selected)
{
    Lock();
    tlsPort = selected;
    UnlockChanged();
}

bool BddTargetLoggerCollector_SetTlsPeerName(const char* name)
{
    size_t length = strlen(name);
    bool fits = length < sizeof(tlsPeerName);
    if (fits)
    {
        Lock();
        (void) memcpy(tlsPeerName, name, length + 1U);
        UnlockChanged();
    }
    return fits;
}

static void Lock(void)
{
    (void) k_mutex_lock(&collectorLock, K_FOREVER);
}

static void UnlockChanged(void)
{
    (void) k_mutex_unlock(&collectorLock);
    (void) atomic_inc(&version);
}
