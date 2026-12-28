/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGPOSIXDUALSTACKDATAGRAMPRIVATE_H
#define SOLIDSYSLOGPOSIXDUALSTACKDATAGRAMPRIVATE_H

#include <stdint.h>

#include <stdbool.h>

#include "SolidSyslogDatagramDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogPosixDualStackDatagramErrors.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogPosixDualStackDatagram
{
    struct SolidSyslogDatagram Base;
    int Fd;
    /* Open has been called and Close has not; the socket itself waits for the
     * first SendTo, so Fd cannot say this. */
    bool IsOpen;
    bool Connected;
    /* The family of the destination last sent to, and so of the socket held. */
    bool IsIpv6;
};

void SolidSyslogPosixDualStackDatagram_Initialise(struct SolidSyslogDatagram* base);
void SolidSyslogPosixDualStackDatagram_Cleanup(struct SolidSyslogDatagram* base);

static inline void PosixDualStackDatagram_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogDatagramErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogPosixDualStackDatagramErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGPOSIXDUALSTACKDATAGRAMPRIVATE_H */
