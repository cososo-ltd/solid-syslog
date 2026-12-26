/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H
#define SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogCaptureState.h"
#include "SolidSyslogDiscardPolicy.h"

struct SolidSyslog;
struct SolidSyslogBlockDevice;
struct SolidSyslogBuffer;
struct SolidSyslogEndpoint;
struct SolidSyslogHeaderField;
struct SolidSyslogResolver;
struct SolidSyslogSecurityPolicy;
struct SolidSyslogSender;
struct SolidSyslogStore;
struct SolidSyslogStructuredData;

/* The collector the logger holds, as each transport's sender asks for it: the
 * host with the application's port, or the port Kconfig names for the
 * transport that asks, and a number that moves when the collector does. */
void SolidSyslogZephyrLogger_GetEndpoint(struct SolidSyslogEndpoint* endpoint, uint16_t kconfigPort);
uint32_t SolidSyslogZephyrLogger_GetEndpointVersion(void* context);
/* The name the collector's certificate is checked against. It is where it is
 * for as long as the program runs, and what it holds follows the collector. */
const char* SolidSyslogZephyrLogger_GetTlsPeerName(void);

/* The APP-NAME Kconfig names, as a header-field callback. It reads only
 * constants, so it runs in user mode as well as in supervisor mode. */
void SolidSyslogZephyrLogger_GetAppName(struct SolidSyslogHeaderField* field, void* context);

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
/* Kconfig's name for the collector's certificate, which is empty where it
 * gives none and in a build without TLS. */
const char* SolidSyslogZephyrLoggerTls_GetKconfigPeerName(void);

/* Where SolidSyslog's faults go, one source file per Kconfig choice: Zephyr's
 * log, a function the application defines, or nowhere the logger chooses. The
 * logger calls it before it creates anything, so that a fault in creating is
 * reported too. */
void SolidSyslogZephyrLoggerErrorHandler_Install(void);

/* The structured data the application adds to every record, one source file
 * per Kconfig choice: what the application answers for each index Kconfig
 * counts, written to that many places from elements on, or none. */
void SolidSyslogZephyrLoggerStructuredData_Get(struct SolidSyslogStructuredData** elements);

/* Whether the device captures, one source file per Kconfig choice: what the
 * application answers, or always. */
enum SolidSyslogCaptureState SolidSyslogZephyrLoggerCapture_GetState(void* context);

/* The service thread's part: the one that defines the thread and wakes it,
 * or the one for a build that leaves the thread out. */
struct SolidSyslogBuffer* SolidSyslogZephyrLoggerThread_WrapBuffer(struct SolidSyslogBuffer* inner);
void SolidSyslogZephyrLoggerThread_UnwrapBuffer(struct SolidSyslogBuffer* buffer);
void SolidSyslogZephyrLoggerThread_Stop(void);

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

/* Whether the store may be used, one source file per Kconfig choice: what
 * the application answers, or always. */
bool SolidSyslogZephyrLoggerStoreReadiness_IsReady(void* context);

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
