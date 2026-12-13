/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Portable category constants (uint16_t macros) for the Channel role:
 *  SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED and
 *  SOLIDSYSLOG_CAT_CHANNEL_REQUEST_REFUSED. */
#ifndef SOLIDSYSLOGCHANNELCATEGORIES_H
#define SOLIDSYSLOGCHANNELCATEGORIES_H

#include <stdint.h>

#include "SolidSyslogErrorCategory.h"

/**
 * Portable Channel-role error categories. Any Channel implementation reuses
 * these; a portable handler switch on event->Category reacts to a failing
 * channel identically whatever carries the request.
 */

/** The channel's mechanism failed on the system side: what carries requests
 *  could not be opened, or a read from it failed. event->Source names which
 *  channel, and event->Detail the fault; where the call left a code,
 *  HasNativeCode is set and event->NativeCode carries it. */
#define SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED ((uint16_t) (SOLIDSYSLOG_CAT_CHANNEL_BASE + 1U))

/** A request arrived that the system side could not rebuild, so no record was
 *  made from it. event->Detail says what was wrong with it. */
#define SOLIDSYSLOG_CAT_CHANNEL_REQUEST_REFUSED ((uint16_t) (SOLIDSYSLOG_CAT_CHANNEL_BASE + 2U))

#endif /* SOLIDSYSLOGCHANNELCATEGORIES_H */
