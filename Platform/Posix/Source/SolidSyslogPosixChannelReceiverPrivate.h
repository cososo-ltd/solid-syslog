/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGPOSIXCHANNELRECEIVERPRIVATE_H
#define SOLIDSYSLOGPOSIXCHANNELRECEIVERPRIVATE_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/un.h>

#include "SolidSyslogError.h"
#include "SolidSyslogPosixChannelReceiver.h"
#include "SolidSyslogPosixChannelReceiverErrors.h"
#include "SolidSyslogPosixChannelWire.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogPosixChannelReceiver
{
    struct SolidSyslog* Logger;
    struct sockaddr_un Address;
    int Fd;
    uint8_t Datagram[SOLIDSYSLOG_POSIX_CHANNEL_WIRE_MAX_BYTES];
};

void SolidSyslogPosixChannelReceiver_Initialise(
    struct SolidSyslogPosixChannelReceiver* self,
    const struct SolidSyslogPosixChannelReceiverConfig* config
);
void SolidSyslogPosixChannelReceiver_Cleanup(struct SolidSyslogPosixChannelReceiver* self);

#endif /* SOLIDSYSLOGPOSIXCHANNELRECEIVERPRIVATE_H */
