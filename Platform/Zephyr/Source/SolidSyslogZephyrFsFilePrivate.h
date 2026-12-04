/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#ifndef SOLIDSYSLOGZEPHYRFSFILEPRIVATE_H
#define SOLIDSYSLOGZEPHYRFSFILEPRIVATE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogFileDefinition.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrFsFileErrors.h"

#include <zephyr/fs/fs.h>

struct SolidSyslogZephyrFsFile
{
    struct SolidSyslogFile Base;
    struct fs_file_t Handle;
    bool IsOpen;
};

void SolidSyslogZephyrFsFile_Initialise(struct SolidSyslogFile* base);
void SolidSyslogZephyrFsFile_Cleanup(struct SolidSyslogFile* base);

static inline void ZephyrFsFile_Report(
    enum SolidSyslogSeverity severity,
    uint16_t category,
    enum SolidSyslogFileErrors code
)
{
    SolidSyslog_Error(severity, &SolidSyslogZephyrFsFileErrorSource, category, (int32_t) code);
}

#endif /* SOLIDSYSLOGZEPHYRFSFILEPRIVATE_H */
