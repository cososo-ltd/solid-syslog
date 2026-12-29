/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGLWIPRAWDATAGRAMPRIVATE_H
#define SOLIDSYSLOGLWIPRAWDATAGRAMPRIVATE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogLwipRawDatagram.h"
#include "SolidSyslogLwipRawDatagramErrors.h"
#include "SolidSyslogPrival.h"

struct udp_pcb;

struct SolidSyslogLwipRawDatagram
{
    struct SolidSyslogDatagram Base;
    struct SolidSyslogLwipRawDatagramConfig Config;
    struct udp_pcb* Pcb;
    bool SendsOverIpv6;
};

void SolidSyslogLwipRawDatagram_Initialise(
    struct SolidSyslogDatagram* base,
    const struct SolidSyslogLwipRawDatagramConfig* config
);
void SolidSyslogLwipRawDatagram_Cleanup(struct SolidSyslogDatagram* base);

static inline void LwipRawDatagram_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogDatagramErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogLwipRawDatagramErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGLWIPRAWDATAGRAMPRIVATE_H */
