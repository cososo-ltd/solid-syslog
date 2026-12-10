/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRCHANNELPRIVATE_H
#define SOLIDSYSLOGZEPHYRCHANNELPRIVATE_H

#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrChannel.h"
#include "SolidSyslogZephyrChannelErrors.h"

struct SolidSyslogRequest;

/* A user-mode thread reads this, and can write it. Nothing the system side
 * acts on is kept here: Index is a number the system call checks, and the
 * logger it stands for is in supervisor memory. */
struct SolidSyslogZephyrChannel
{
    struct SolidSyslogChannel Base;
    size_t Index;
};

void SolidSyslogZephyrChannel_Initialise(
    struct SolidSyslogZephyrChannel* self,
    size_t index,
    const struct SolidSyslogZephyrChannelConfig* config
);
void SolidSyslogZephyrChannel_Cleanup(struct SolidSyslogChannel* base);

/* The system side of the call: makes the record with the logger that the
 * channel at index was created with. */
void SolidSyslogZephyrChannel_LogRequest(size_t index, const struct SolidSyslogRequest* request);

static inline void ZephyrChannel_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogChannelErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrChannelErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRCHANNELPRIVATE_H */
