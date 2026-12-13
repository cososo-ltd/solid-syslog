/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H
#define SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H

struct SolidSyslogStructuredData;

/* Each is one of two source files, which the build chooses between: the one
 * that creates the piece, or the one that answers NULL for a build without. */
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerOrigin_Create(void);
struct SolidSyslogStructuredData* SolidSyslogZephyrLoggerTimeQuality_Create(void);

#endif /* SOLIDSYSLOGZEPHYRLOGGERPRIVATE_H */
