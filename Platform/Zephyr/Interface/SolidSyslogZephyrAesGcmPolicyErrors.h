/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Source identity for the ZephyrAesGcmPolicy adapter; the detail codes it reports are
 *  the portable ones in SolidSyslogAesGcmPolicyErrors.h. */
#ifndef SOLIDSYSLOGZEPHYRAESGCMPOLICYERRORS_H
#define SOLIDSYSLOGZEPHYRAESGCMPOLICYERRORS_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogAesGcmPolicyErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Identity for events raised by a ZephyrAesGcmPolicy. A handler matches by
     *  address (event->Source == &SolidSyslogZephyrAesGcmPolicyErrorSource), then reads
     *  event->Detail as an enum SolidSyslogAesGcmPolicyErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogZephyrAesGcmPolicyErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRAESGCMPOLICYERRORS_H */
