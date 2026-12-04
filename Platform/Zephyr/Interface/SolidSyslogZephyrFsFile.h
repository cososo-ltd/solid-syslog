/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/** @file
 *  File I/O through Zephyr's filesystem layer behind the SolidSyslogFile
 *  vtable, for a file-backed BlockDevice or Store. It works over whichever
 *  filesystem is mounted where its path points. fs_sync runs after every
 *  complete write, so a power loss never loses a record the BlockStore
 *  already claimed it stored. The integrator mounts the filesystem and keeps
 *  ownership of it. */
#ifndef SOLIDSYSLOGZEPHYRFSFILE_H
#define SOLIDSYSLOGZEPHYRFSFILE_H

#include "SolidSyslogExternC.h"

struct SolidSyslogFile;

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** Create a file. Every path it is later given is an absolute one that
     *  starts with a mount point, as fs_open takes it. */
    struct SolidSyslogFile* SolidSyslogZephyrFsFile_Create(void);
    /** Release the pool slot, closing the file first. */
    void SolidSyslogZephyrFsFile_Destroy(struct SolidSyslogFile * base);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRFSFILE_H */
