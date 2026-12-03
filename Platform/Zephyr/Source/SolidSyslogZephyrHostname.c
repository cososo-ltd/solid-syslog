/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrHostname.h"

#include <zephyr/net/hostname.h>

#include "SolidSyslogHeaderField.h"

void SolidSyslogZephyr_GetHostname(struct SolidSyslogHeaderField* field, void* context)
{
    (void) context;
    SolidSyslogHeaderField_PrintUsAscii(field, net_hostname_get(), NET_HOSTNAME_MAX_LEN);
}
