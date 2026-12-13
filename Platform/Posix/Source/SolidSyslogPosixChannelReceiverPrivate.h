/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGPOSIXCHANNELRECEIVERPRIVATE_H
#define SOLIDSYSLOGPOSIXCHANNELRECEIVERPRIVATE_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>
#include <sys/un.h>

#include "SolidSyslogError.h"
#include "SolidSyslogPosixChannelReceiver.h"
#include "SolidSyslogPosixChannelReceiverErrors.h"
#include "SolidSyslogPrival.h"

enum
{
    SOLIDSYSLOG_POSIX_CHANNEL_RECEIVER_NO_SOCKET = -1
};

struct SolidSyslogPosixChannelReceiver
{
    struct SolidSyslog* Logger;
    struct sockaddr_un Address;
    int Fd;
    bool KnowsItsFile;
    dev_t FileDevice;
    ino_t FileInode;
    bool IsRefusingRequests;
    bool IsFailingToReceive;
};

/* False where the socket could not be opened and bound, which it has
 * reported. */
bool SolidSyslogPosixChannelReceiver_Initialise(
    struct SolidSyslogPosixChannelReceiver* self,
    const struct SolidSyslogPosixChannelReceiverConfig* config
);
void SolidSyslogPosixChannelReceiver_Cleanup(struct SolidSyslogPosixChannelReceiver* self);

static inline void PosixChannelReceiver_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogChannelErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogPosixChannelReceiverErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGPOSIXCHANNELRECEIVERPRIVATE_H */
