/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  Source identity for the PosixChannelReceiver adapter; the detail codes it
 *  reports are the portable ones in SolidSyslogChannelErrors.h. */
#ifndef SOLIDSYSLOGPOSIXCHANNELRECEIVERERRORS_H
#define SOLIDSYSLOGPOSIXCHANNELRECEIVERERRORS_H

#include "SolidSyslogChannelErrors.h"
#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /** Identity for events raised by a PosixChannelReceiver. A handler matches by address
     *  (event->Source == &SolidSyslogPosixChannelReceiverErrorSource), then reads event->Detail as an
     *  enum SolidSyslogChannelErrors. */
    extern const struct SolidSyslogErrorSource SolidSyslogPosixChannelReceiverErrorSource;

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGPOSIXCHANNELRECEIVERERRORS_H */
