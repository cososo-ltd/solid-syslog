/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Source identity for the ZephyrAtomicCounter adapter; the detail codes it reports are
 *  the portable ones in SolidSyslogAtomicCounterErrors.h. */
#ifndef SOLIDSYSLOGZEPHYRATOMICCOUNTERERRORS_H
#define SOLIDSYSLOGZEPHYRATOMICCOUNTERERRORS_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogAtomicCounterErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Identity for events raised by a ZephyrAtomicCounter. A handler matches by address
     *  (event->Source == &SolidSyslogZephyrAtomicCounterErrorSource), then reads event->Detail as an
     *  enum SolidSyslogAtomicCounterErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrAtomicCounterErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRATOMICCOUNTERERRORS_H */
