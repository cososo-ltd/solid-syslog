/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H
#define SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogDiscardPolicy.h"

struct SolidSyslog;
struct SolidSyslogBlockDevice;
struct SolidSyslogBuffer;
struct SolidSyslogEndpointHost;
struct SolidSyslogHeaderField;
struct SolidSyslogResolver;
struct SolidSyslogSecurityPolicy;
struct SolidSyslogSender;
struct SolidSyslogStore;
struct SolidSyslogStructuredData;

/* The collector's host as it stands, and a number that moves when it does:
 * what each transport's endpoint is made from. */
void SolidSyslogZephyrLogger_WriteHost(struct SolidSyslogEndpointHost* host);
/* The same, and the host as a string as well: name holds SOLIDSYSLOG_MAX_HOST_SIZE bytes. */
void SolidSyslogZephyrLogger_WriteHostAndName(struct SolidSyslogEndpointHost* host, char* name);
uint32_t SolidSyslogZephyrLogger_GetHostVersion(void* context);

/* The APP-NAME Kconfig names, as a header-field callback. It reads only
 * constants, so it runs in user mode as well as in supervisor mode. */
void SolidSyslogZephyrLogger_WriteAppName(struct SolidSyslogHeaderField* field, void* context);

/* What Kconfig chose for a record that does not fit, for the buffer, the
 * logger and the store alike. */
enum SolidSyslogDiscardPolicy SolidSyslogZephyrLogger_GetDiscardPolicy(void* context);

/* Each is one of two source files, which the build chooses between: the one
 * that creates the piece, or the one that answers NULL for a build without. */
struct SolidSyslogSender* SolidSyslogZephyrLoggerUdp_Create(struct SolidSyslogResolver* resolver);
struct SolidSyslogSender* SolidSyslogZephyrLoggerTcp_Create(struct SolidSyslogResolver* resolver);
struct SolidSyslogSender* SolidSyslogZephyrLoggerTls_Create(struct SolidSyslogResolver* resolver);
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerOrigin_Create(void);
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerTimeQuality_Create(void);
void SolidSyslogZephyrLoggerUdp_Destroy(void);
void SolidSyslogZephyrLoggerTcp_Destroy(void);
void SolidSyslogZephyrLoggerTls_Destroy(void);
void SolidSyslogZephyrLoggerOrigin_Destroy(struct SolidSyslogStructuredData* origin);
void SolidSyslogZephyrLoggerTimeQuality_Destroy(struct SolidSyslogStructuredData* timeQuality);

/* The service thread's part: the one that defines the thread and wakes it,
 * or the one for a build that leaves the thread out. */
struct SolidSyslogBuffer* SolidSyslogZephyrLoggerThread_WrapBuffer(struct SolidSyslogBuffer* inner);
void SolidSyslogZephyrLoggerThread_UnwrapBuffer(struct SolidSyslogBuffer* buffer);
void SolidSyslogZephyrLoggerThread_Stop(void);
void SolidSyslogZephyrLoggerThread_Wake(void);

/* One turn of the service thread: a pass, then the wait the pass asks for. */
void SolidSyslogZephyrLoggerThread_ServiceOnce(void);

/* The channel's part: the one that creates a channel onto the logger, or the
 * one for a build without. */
void SolidSyslogZephyrLoggerChannel_Create(struct SolidSyslog* logger);
void SolidSyslogZephyrLoggerChannel_Destroy(void);

/* The store's part: the one that creates a block store, or the one that
 * answers the Null store for a build without. */
struct SolidSyslogStore* SolidSyslogZephyrLoggerStore_Create(void);
void SolidSyslogZephyrLoggerStore_Destroy(void);
bool SolidSyslogZephyrLoggerStore_IsReady(void* context);

/* What the block store keeps its blocks in, one source file per Kconfig
 * choice: files, or a flash partition. */
struct SolidSyslogBlockDevice* SolidSyslogZephyrLoggerStoreDevice_Create(void);
void SolidSyslogZephyrLoggerStoreDevice_Destroy(void);

/* What seals a stored record, one source file per Kconfig choice: nothing,
 * which is NULL, or a policy under the key Kconfig names. */
struct SolidSyslogSecurityPolicy* SolidSyslogZephyrLoggerStorePolicy_Create(void);
void SolidSyslogZephyrLoggerStorePolicy_Destroy(void);

/* Where a record is formatted: one source file per Kconfig choice. */
struct SolidSyslogScratch* SolidSyslogZephyrLoggerScratch_Create(void);
void SolidSyslogZephyrLoggerScratch_Destroy(void);

#endif /* SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H */
