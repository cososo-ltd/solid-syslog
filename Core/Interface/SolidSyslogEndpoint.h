/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The destination a sender is directed at (host sink + port) and the callbacks
 *  a sender uses to pull it and to detect when it changes. */
#ifndef SOLIDSYSLOGENDPOINT_H
#define SOLIDSYSLOGENDPOINT_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    enum
    {
        SOLIDSYSLOG_MAX_HOST_SIZE = 256 /**< Bound on the destination host a callback may write, in bytes. */
    };

    struct SolidSyslogEndpointHost;

    /** The destination a sender is directed at. The callback fills this in, not
     *  the sender: Host is a library-provided sink the user writes the host into
     *  (it cannot reach the raw formatter), Port the user assigns directly. */
    struct SolidSyslogEndpoint
    {
        struct SolidSyslogEndpointHost* Host;
        uint16_t Port;
    };

    /** Called by the sender to pull the current destination into @p endpoint.
     *  @p context is EndpointContext, passed through unchanged. */
    typedef void (*SolidSyslogEndpointFunction)(struct SolidSyslogEndpoint* endpoint, void* context);

    /** Returns a monotonic version the user bumps on any change to host or port.
     *  The sender polls this every Send, and where the version differs from the
     *  last it acted on drops what it holds and pulls the endpoint again, so it
     *  must be cheap and pure. The endpoint is pulled for every connection
     *  attempt as well, whatever the version.
     *  @p context is EndpointContext, passed through unchanged. */
    typedef uint32_t (*SolidSyslogEndpointVersionFunction)(void* context);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGENDPOINT_H */
