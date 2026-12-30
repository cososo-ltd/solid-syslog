/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGLWIPSOCKETDUALSTACKDATAGRAMPRIVATE_H
#define SOLIDSYSLOGLWIPSOCKETDUALSTACKDATAGRAMPRIVATE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogLwipSocketDualStackDatagram.h"
#include "SolidSyslogLwipSocketDualStackDatagramErrors.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogLwipSocketDualStackDatagram
{
    struct SolidSyslogDatagram Base;
    struct SolidSyslogLwipSocketDualStackDatagramConfig Config;
    int Fd;
    bool IsOpen;
    bool IsIpv6;
};

void SolidSyslogLwipSocketDualStackDatagram_Initialise(
    struct SolidSyslogDatagram* base,
    const struct SolidSyslogLwipSocketDualStackDatagramConfig* config
);
void SolidSyslogLwipSocketDualStackDatagram_Cleanup(struct SolidSyslogDatagram* base);

static inline void LwipSocketDualStackDatagram_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogDatagramErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogLwipSocketDualStackDatagramErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGLWIPSOCKETDUALSTACKDATAGRAMPRIVATE_H */
