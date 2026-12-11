/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The no-op Channel Null object: it carries nothing, so an event logged
 *  through it is dropped. */
#ifndef SOLIDSYSLOGNULLCHANNEL_H
#define SOLIDSYSLOGNULLCHANNEL_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Submit does nothing, and the channel has no identity callbacks. */
    struct SolidSyslogChannel* SolidSyslogNullChannel_Get(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGNULLCHANNEL_H */
