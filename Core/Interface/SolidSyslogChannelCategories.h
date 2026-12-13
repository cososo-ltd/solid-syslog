/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Portable category constants (uint16_t macros) for the Channel role:
 *  SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED,
 *  SOLIDSYSLOG_CAT_CHANNEL_REQUEST_REFUSED and
 *  SOLIDSYSLOG_CAT_CHANNEL_REQUESTS_LOST. */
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

/** Requests were lost on their way to the system side, so no record was made
 *  from them and none took a sequenceId. The caller's side counted them, and
 *  the count came with the next request to arrive: HasNativeCode is set and
 *  event->NativeCode carries it. The count is the caller's word. */
#define SOLIDSYSLOG_CAT_CHANNEL_REQUESTS_LOST ((uint16_t) (SOLIDSYSLOG_CAT_CHANNEL_BASE + 3U))

#endif /* SOLIDSYSLOGCHANNELCATEGORIES_H */
