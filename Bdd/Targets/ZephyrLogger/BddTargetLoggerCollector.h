#ifndef BDDTARGETLOGGERCOLLECTOR_H
#define BDDTARGETLOGGERCOLLECTOR_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogZephyrLoggerApplication.h"

/* The collector this application answers the logger with, as the harness
 * last set it. The logger asks through SolidSyslogZephyrLogger_GetCollector
 * and SolidSyslogZephyrLogger_GetCollectorVersion, which this defines, so a
 * setting here is all it takes for the logger to follow. */

/* `set host`, `set port` and `set collector HOST:PORT`, the last of which
 * moves both in one change. An empty host forgets the collector. Answers
 * whether the setting was one of these and was applied. */
bool BddTargetLoggerCollector_SetByName(const char* name, const char* value);

void BddTargetLoggerCollector_SelectTransport(enum SolidSyslogZephyrLoggerTransport transport);

/* The port of the collector's TLS listener, which is not the one its other
 * transports use, and the name its certificate must be for. */
void BddTargetLoggerCollector_SetTlsPort(uint16_t port);
bool BddTargetLoggerCollector_SetTlsPeerName(const char* name);

#endif /* BDDTARGETLOGGERCOLLECTOR_H */
