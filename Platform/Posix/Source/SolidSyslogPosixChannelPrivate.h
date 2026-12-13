/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGPOSIXCHANNELPRIVATE_H
#define SOLIDSYSLOGPOSIXCHANNELPRIVATE_H

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/un.h>

#include "SolidSyslogChannelDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogPosixChannel.h"
#include "SolidSyslogPosixChannelErrors.h"
#include "SolidSyslogPrival.h"

struct SolidSyslogPosixChannel
{
    struct SolidSyslogChannel Base;
    struct sockaddr_un Receiver;
    int Fd;
    pthread_mutex_t LostLock;
    uint32_t Lost;
};

/* False where the socket could not be opened, which it has reported. */
bool SolidSyslogPosixChannel_Initialise(
    struct SolidSyslogPosixChannel* self,
    const struct SolidSyslogPosixChannelConfig* config
);
void SolidSyslogPosixChannel_Cleanup(struct SolidSyslogChannel* base);

static inline void PosixChannel_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogChannelErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogPosixChannelErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGPOSIXCHANNELPRIVATE_H */
