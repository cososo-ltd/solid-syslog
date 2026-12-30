/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRDATAGRAMPRIVATE_H
#define SOLIDSYSLOGZEPHYRDATAGRAMPRIVATE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogZephyrDatagram.h"
#include "SolidSyslogZephyrDatagramErrors.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogZephyrDatagram
{
    struct SolidSyslogDatagram Base;
    struct SolidSyslogZephyrDatagramConfig Config;
    int Fd;
    bool IsOpen;
    bool Connected;
    bool IsIpv6;
    bool LastSendRefusedForSize;
};

void SolidSyslogZephyrDatagram_Initialise(
    struct SolidSyslogDatagram* base,
    const struct SolidSyslogZephyrDatagramConfig* config
);
void SolidSyslogZephyrDatagram_Cleanup(struct SolidSyslogDatagram* base);

static inline void ZephyrDatagram_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogDatagramErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrDatagramErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRDATAGRAMPRIVATE_H */
