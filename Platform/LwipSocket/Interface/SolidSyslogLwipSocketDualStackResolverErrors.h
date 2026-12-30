/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Source identity for the LwipSocketDualStackResolver adapter; the detail codes it
 *  reports are the portable ones in SolidSyslogResolverErrors.h. */
#ifndef SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVERERRORS_H
#define SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVERERRORS_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogResolverErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Identity for events raised by a LwipSocketDualStackResolver. A handler matches by
     *  address (event->Source == &SolidSyslogLwipSocketDualStackResolverErrorSource), then
     *  reads event->Detail as an enum SolidSyslogResolverErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogLwipSocketDualStackResolverErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGLWIPSOCKETDUALSTACKRESOLVERERRORS_H */
