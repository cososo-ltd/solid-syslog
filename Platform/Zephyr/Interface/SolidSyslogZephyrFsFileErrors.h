/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Source identity for the ZephyrFsFile adapter; the detail codes it reports
 *  are the portable ones in SolidSyslogFileErrors.h. */
#ifndef SOLIDSYSLOGZEPHYRFSFILEERRORS_H
#define SOLIDSYSLOGZEPHYRFSFILEERRORS_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogFileErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Identity for events raised by a ZephyrFsFile. A handler matches by
     *  address (event->Source == &SolidSyslogZephyrFsFileErrorSource), then
     *  reads event->Detail as an enum SolidSyslogFileErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrFsFileErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRFSFILEERRORS_H */
