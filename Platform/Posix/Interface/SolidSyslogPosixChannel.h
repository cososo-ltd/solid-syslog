/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  A Channel for a process that does not hold the logger: each event crosses
 *  as one datagram on a Unix-domain socket to the process that does, where a
 *  SolidSyslogPosixChannelReceiver makes the record.
 *
 *  A send never waits. A request that cannot be sent - no receiver is bound
 *  to the socket, or its queue is full - is dropped and counted, and the
 *  count goes with the next request that is sent, for the receiver to
 *  report. */
#ifndef SOLIDSYSLOGPOSIXCHANNEL_H
#define SOLIDSYSLOGPOSIXCHANNEL_H

#include "SolidSyslogExternC.h"
#include "SolidSyslogHeaderFieldFunction.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogChannel;

    struct SolidSyslogPosixChannelConfig
    {
        /** The path of the receiver's socket. It is copied, so it need not
         *  outlive Create. The receiver need not be there yet: each request
         *  is addressed to the path when it is sent. */
        const char* SocketPath;
        SolidSyslogHeaderFieldFunction
            GetAppName; /**< Writes the APP-NAME of what logs through this channel. NULL gives NILVALUE. */
        void* GetAppNameContext; /**< Passed to GetAppName unchanged. */
        SolidSyslogHeaderFieldFunction GetProcessId; /**< As GetAppName, for PROCID. */
        void* GetProcessIdContext; /**< Passed to GetProcessId unchanged. */
    };

    /** A NULL config or SocketPath, a path too long for a socket address, a
     *  socket that cannot be opened, or an exhausted pool, is reported and
     *  gives a channel that carries nothing. Threads may log through one
     *  channel at once. */
    struct SolidSyslogChannel* SolidSyslogPosixChannel_Create(const struct SolidSyslogPosixChannelConfig* config);
    /** Release the pool slot and close the socket. Stop logging through the
     *  handle first. */
    void SolidSyslogPosixChannel_Destroy(struct SolidSyslogChannel * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGPOSIXCHANNEL_H */
