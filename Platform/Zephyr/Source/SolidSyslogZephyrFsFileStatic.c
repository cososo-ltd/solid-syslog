/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrFsFile.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNullFile.h"
#include "SolidSyslogPoolAllocator.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogTunables.h"
#include "SolidSyslogZephyrFsFileErrors.h"
#include "SolidSyslogZephyrFsFilePrivate.h"

struct SolidSyslogFile;

static inline size_t ZephyrFsFile_IndexFromHandle(const struct SolidSyslogFile* base);
static inline void ZephyrFsFile_CleanupAtIndex(size_t index, void* context);

static bool ZephyrFsFile_InUse[SOLIDSYSLOG_FILE_POOL_SIZE];
static struct SolidSyslogZephyrFsFile ZephyrFsFile_Pool[SOLIDSYSLOG_FILE_POOL_SIZE];
static struct SolidSyslogPoolAllocator ZephyrFsFile_Allocator = {ZephyrFsFile_InUse, SOLIDSYSLOG_FILE_POOL_SIZE};

struct SolidSyslogFile* SolidSyslogZephyrFsFile_Create(void)
{
    size_t index = SolidSyslogPoolAllocator_AcquireFirstFree(&ZephyrFsFile_Allocator);
    struct SolidSyslogFile* handle = SolidSyslogNullFile_Get();
    if (SolidSyslogPoolAllocator_IndexIsValid(&ZephyrFsFile_Allocator, index) == true)
    {
        SolidSyslogZephyrFsFile_Initialise(&ZephyrFsFile_Pool[index].Base);
        handle = &ZephyrFsFile_Pool[index].Base;
    }
    else
    {
        ZephyrFsFile_Report(
            SOLIDSYSLOG_POOL_EXHAUSTED_SEVERITY,
            SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
            SOLIDSYSLOG_FILE_ERROR_POOL_EXHAUSTED
        );
    }
    return handle;
}

void SolidSyslogZephyrFsFile_Destroy(struct SolidSyslogFile* base)
{
    size_t index = ZephyrFsFile_IndexFromHandle(base);
    bool released =
        SolidSyslogPoolAllocator_IndexIsValid(&ZephyrFsFile_Allocator, index) &&
        SolidSyslogPoolAllocator_FreeIfInUse(&ZephyrFsFile_Allocator, index, ZephyrFsFile_CleanupAtIndex, NULL);
    if (!released)
    {
        ZephyrFsFile_Report(
            SOLIDSYSLOG_UNKNOWN_DESTROY_SEVERITY,
            SOLIDSYSLOG_CAT_UNKNOWN_DESTROY,
            SOLIDSYSLOG_FILE_ERROR_UNKNOWN_DESTROY
        );
    }
}

static inline size_t ZephyrFsFile_IndexFromHandle(const struct SolidSyslogFile* base)
{
    size_t result = SOLIDSYSLOG_FILE_POOL_SIZE;
    for (size_t poolIndex = 0U; poolIndex < SOLIDSYSLOG_FILE_POOL_SIZE; poolIndex++)
    {
        if (base == &ZephyrFsFile_Pool[poolIndex].Base)
        {
            result = poolIndex;
            break;
        }
    }
    return result;
}

static inline void ZephyrFsFile_CleanupAtIndex(size_t index, void* context)
{
    (void) context;
    SolidSyslogZephyrFsFile_Cleanup(&ZephyrFsFile_Pool[index].Base);
}
