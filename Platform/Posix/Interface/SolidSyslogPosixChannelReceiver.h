/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  The logger's end of a SolidSyslogPosixChannel: a Unix-domain datagram
 *  socket that requests from other processes arrive on, and a Service call
 *  that makes a record from each.
 *
 *  Who may log is who may write to the socket's file, which Mode sets. */
#ifndef SOLIDSYSLOGPOSIXCHANNELRECEIVER_H
#define SOLIDSYSLOGPOSIXCHANNELRECEIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslog;
    struct SolidSyslogPosixChannelReceiver;

    struct SolidSyslogPosixChannelReceiverConfig
    {
        struct SolidSyslog* Logger; /**< The logger that makes the records. */
        /** Where the socket is bound. It is copied, so it need not outlive
         *  Create. A socket file already at the path is removed first, so a
         *  receiver that starts on a path another still holds takes it over
         *  without an error. A path that holds anything else, or that
         *  cannot be examined, is refused, and what it holds is left. */
        const char* SocketPath;
        /** The permission bits of the socket's file, as chmod takes them. The
         *  file never exists with wider ones. */
        uint32_t Mode;
    };

    /** A NULL config, Logger or SocketPath, a path too long for a socket
     *  address or holding something other than a socket, a socket that
     *  cannot be opened and bound with its mode, or an
     *  exhausted pool, is reported and gives a receiver that receives
     *  nothing. The pool holds SOLIDSYSLOG_CHANNEL_POOL_SIZE receivers. */
    struct SolidSyslogPosixChannelReceiver* SolidSyslogPosixChannelReceiver_Create(
        const struct SolidSyslogPosixChannelReceiverConfig* config
    );
    /** Release the pool slot, close the socket and remove its file. A file
     *  another receiver has since put at the path is left. */
    void SolidSyslogPosixChannelReceiver_Destroy(struct SolidSyslogPosixChannelReceiver * receiver);

    /** Take one waiting request, if there is one, and pass it to
     *  SolidSyslog_LogRequest. A request that says others were lost before it
     *  is reported first, as SOLIDSYSLOG_CAT_CHANNEL_REQUESTS_LOST with their
     *  count. It never waits. True where a request was
     *  taken, whether or not a record was made from it, so a caller with
     *  nothing else to do calls again; false where none was waiting. Call it
     *  from the task that calls SolidSyslog_Service, or from any other. */
    bool SolidSyslogPosixChannelReceiver_Service(struct SolidSyslogPosixChannelReceiver * receiver);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGPOSIXCHANNELRECEIVER_H */
