/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H
#define SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H

#include <stdint.h>

struct SolidSyslogEndpointHost;
struct SolidSyslogResolver;
struct SolidSyslogSender;
struct SolidSyslogStructuredData;

/* The collector's host as it stands, and a number that moves when it does:
 * what each transport's endpoint is made from. */
void SolidSyslogZephyrLogger_WriteHost(struct SolidSyslogEndpointHost* host);
uint32_t SolidSyslogZephyrLogger_GetHostVersion(void* context);

/* Each is one of two source files, which the build chooses between: the one
 * that creates the piece, or the one that answers NULL for a build without. */
struct SolidSyslogSender* SolidSyslogZephyrLoggerUdp_Create(struct SolidSyslogResolver* resolver);
struct SolidSyslogSender* SolidSyslogZephyrLoggerTcp_Create(struct SolidSyslogResolver* resolver);
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerOrigin_Create(void);
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerTimeQuality_Create(void);

#endif /* SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H */
