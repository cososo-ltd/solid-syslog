/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrFsFile.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogFileCategories.h"
#include "SolidSyslogFileDefinition.h"
#include "SolidSyslogFileErrors.h"
#include "SolidSyslogNullFile.h"
#include "SolidSyslogZephyrFsFilePrivate.h"

#include <zephyr/fs/fs.h>

const struct SolidSyslogErrorSource SolidSyslogZephyrFsFileErrorSource = {"ZephyrFsFile", SolidSyslogFileErrors_Name};

/* The File contract says Open creates the file when absent and never truncates
 * an existing one. */
#define ZEPHYRFSFILE_READ_WRITE_OR_CREATE (FS_O_RDWR | FS_O_CREATE)

static bool ZephyrFsFile_Open(struct SolidSyslogFile* base, const char* path);
static void ZephyrFsFile_Close(struct SolidSyslogFile* base);
static bool ZephyrFsFile_IsOpen(struct SolidSyslogFile* base);
static bool ZephyrFsFile_Read(struct SolidSyslogFile* base, void* buf, size_t count);
static bool ZephyrFsFile_Write(struct SolidSyslogFile* base, const void* buf, size_t count);
static void ZephyrFsFile_SeekTo(struct SolidSyslogFile* base, size_t offset);
static bool ZephyrFsFile_Size(struct SolidSyslogFile* base, size_t* size);
static void ZephyrFsFile_Truncate(struct SolidSyslogFile* base);
static bool ZephyrFsFile_Exists(struct SolidSyslogFile* base, const char* path);
static bool ZephyrFsFile_Delete(struct SolidSyslogFile* base, const char* path);

static inline struct SolidSyslogZephyrFsFile* ZephyrFsFile_SelfFromBase(struct SolidSyslogFile* base);
static inline void ZephyrFsFile_ReportFailure(enum SolidSyslogFileErrors code, int nativeCode);
static inline bool ZephyrFsFile_IsWholeTransfer(ssize_t transferred, size_t count);
static inline bool ZephyrFsFile_Sync(struct SolidSyslogZephyrFsFile* self);

void SolidSyslogZephyrFsFile_Initialise(struct SolidSyslogFile* base)
{
    struct SolidSyslogZephyrFsFile* self = ZephyrFsFile_SelfFromBase(base);
    /* Start from the Null vtable so any slot this adapter has not filled is a
     * safe no-op rather than a NULL dispatch. */
    self->Base = *SolidSyslogNullFile_Get();
    self->Base.Open = ZephyrFsFile_Open;
    self->Base.Close = ZephyrFsFile_Close;
    self->Base.IsOpen = ZephyrFsFile_IsOpen;
    self->Base.Read = ZephyrFsFile_Read;
    self->Base.Write = ZephyrFsFile_Write;
    self->Base.SeekTo = ZephyrFsFile_SeekTo;
    self->Base.Size = ZephyrFsFile_Size;
    self->Base.Truncate = ZephyrFsFile_Truncate;
    self->Base.Exists = ZephyrFsFile_Exists;
    self->Base.Delete = ZephyrFsFile_Delete;
    self->IsOpen = false;
}

static inline struct SolidSyslogZephyrFsFile* ZephyrFsFile_SelfFromBase(struct SolidSyslogFile* base)
{
    return (struct SolidSyslogZephyrFsFile*) base;
}

void SolidSyslogZephyrFsFile_Cleanup(struct SolidSyslogFile* base)
{
    /* Close first: the slot is about to be reusable, and Zephyr would
     * otherwise keep one of its open files for a handle nothing holds. */
    ZephyrFsFile_Close(base);
    /* Overwrite the abstract base with the shared NullFile vtable so
     * use-after-destroy is a safe no-op rather than a NULL-fn-pointer crash. */
    *base = *SolidSyslogNullFile_Get();
}

static bool ZephyrFsFile_Open(struct SolidSyslogFile* base, const char* path)
{
    struct SolidSyslogZephyrFsFile* self = ZephyrFsFile_SelfFromBase(base);
    fs_file_t_init(&self->Handle);
    int result = fs_open(&self->Handle, path, ZEPHYRFSFILE_READ_WRITE_OR_CREATE);
    self->IsOpen = (result == 0);
    if (!self->IsOpen)
    {
        ZephyrFsFile_ReportFailure(SOLIDSYSLOG_FILE_ERROR_OPEN_FAILED, result);
    }
    return self->IsOpen;
}

/* The fault, with the negative errno behind it when Zephyr answered one. A
 * short transfer answers a count, not a code. */
static inline void ZephyrFsFile_ReportFailure(enum SolidSyslogFileErrors code, int nativeCode)
{
    if (nativeCode != 0)
    {
        SolidSyslog_ErrorWithNativeCode(
            SOLIDSYSLOG_FILE_IO_FAILED_SEVERITY,
            &SolidSyslogZephyrFsFileErrorSource,
            SOLIDSYSLOG_CAT_FILE_IO_FAILED,
            (int32_t) code,
            (int32_t) nativeCode
        );
    }
    else
    {
        ZephyrFsFile_Report(SOLIDSYSLOG_FILE_IO_FAILED_SEVERITY, SOLIDSYSLOG_CAT_FILE_IO_FAILED, code);
    }
}

static void ZephyrFsFile_Close(struct SolidSyslogFile* base)
{
    struct SolidSyslogZephyrFsFile* self = ZephyrFsFile_SelfFromBase(base);
    if (self->IsOpen)
    {
        int result = fs_close(&self->Handle);
        /* The file is released whether or not the close could flush. */
        self->IsOpen = false;
        if (result != 0)
        {
            ZephyrFsFile_ReportFailure(SOLIDSYSLOG_FILE_ERROR_CLOSE_FAILED, result);
        }
    }
}

static bool ZephyrFsFile_IsOpen(struct SolidSyslogFile* base)
{
    return ZephyrFsFile_SelfFromBase(base)->IsOpen;
}

static bool ZephyrFsFile_Read(struct SolidSyslogFile* base, void* buf, size_t count)
{
    struct SolidSyslogZephyrFsFile* self = ZephyrFsFile_SelfFromBase(base);
    ssize_t read = fs_read(&self->Handle, buf, count);
    /* A short read answers a count, which the store judges; a failure answers
     * a negative errno. The contract fails them the same way. */
    if (read < 0)
    {
        ZephyrFsFile_ReportFailure(SOLIDSYSLOG_FILE_ERROR_READ_FAILED, (int) read);
    }
    return ZephyrFsFile_IsWholeTransfer(read, count);
}

/* fs_read and fs_write answer a negative errno, or how many bytes moved. */
static inline bool ZephyrFsFile_IsWholeTransfer(ssize_t transferred, size_t count)
{
    return (transferred >= 0) && ((size_t) transferred == count);
}

static bool ZephyrFsFile_Write(struct SolidSyslogFile* base, const void* buf, size_t count)
{
    struct SolidSyslogZephyrFsFile* self = ZephyrFsFile_SelfFromBase(base);
    ssize_t written = fs_write(&self->Handle, buf, count);
    bool committed = false;
    if (ZephyrFsFile_IsWholeTransfer(written, count))
    {
        /* The File contract makes a true return mean the bytes are on the media:
         * the BlockStore treats it as durable across power loss, so the sync is
         * part of the write rather than something a caller arranges. */
        committed = ZephyrFsFile_Sync(self);
    }
    else
    {
        /* A short write has no code behind it. */
        ZephyrFsFile_ReportFailure(SOLIDSYSLOG_FILE_ERROR_WRITE_FAILED, (written < 0) ? (int) written : 0);
    }
    return committed;
}

static inline bool ZephyrFsFile_Sync(struct SolidSyslogZephyrFsFile* self)
{
    int result = fs_sync(&self->Handle);
    if (result != 0)
    {
        ZephyrFsFile_ReportFailure(SOLIDSYSLOG_FILE_ERROR_SYNC_FAILED, result);
    }
    return result == 0;
}

static void ZephyrFsFile_SeekTo(struct SolidSyslogFile* base, size_t offset)
{
    struct SolidSyslogZephyrFsFile* self = ZephyrFsFile_SelfFromBase(base);
    int result = fs_seek(&self->Handle, (off_t) offset, FS_SEEK_SET);
    if (result != 0)
    {
        ZephyrFsFile_ReportFailure(SOLIDSYSLOG_FILE_ERROR_SEEK_FAILED, result);
    }
}

/* Zephyr has no call for an open file's length, so the file is sought to its
 * end and asked where that is. The position is left there: the File contract
 * has the consumer seek before each transfer. */
static bool ZephyrFsFile_Size(struct SolidSyslogFile* base, size_t* size)
{
    struct SolidSyslogZephyrFsFile* self = ZephyrFsFile_SelfFromBase(base);
    int sought = fs_seek(&self->Handle, 0, FS_SEEK_END);
    /* Either call answers a negative errno when it fails. */
    off_t length = (sought == 0) ? fs_tell(&self->Handle) : (off_t) sought;
    bool known = length >= 0;
    if (!known)
    {
        ZephyrFsFile_ReportFailure(SOLIDSYSLOG_FILE_ERROR_SIZE_FAILED, (int) length);
    }
    *size = known ? (size_t) length : 0U;
    return known;
}

/* Seek as well as truncate: the contract leaves the file open at length zero,
 * and the shared position would otherwise sit past the new end. The seek is
 * part of the truncate, so either step failing is the truncate failing. */
static void ZephyrFsFile_Truncate(struct SolidSyslogFile* base)
{
    struct SolidSyslogZephyrFsFile* self = ZephyrFsFile_SelfFromBase(base);
    int result = fs_truncate(&self->Handle, 0);
    if (result == 0)
    {
        result = fs_seek(&self->Handle, 0, FS_SEEK_SET);
    }
    if (result != 0)
    {
        ZephyrFsFile_ReportFailure(SOLIDSYSLOG_FILE_ERROR_TRUNCATE_FAILED, result);
    }
}

/* A path that is not there is the answer, not a fault, so nothing is reported. */
static bool ZephyrFsFile_Exists(struct SolidSyslogFile* base, const char* path)
{
    (void) base;
    struct fs_dirent entry;
    return fs_stat(path, &entry) == 0;
}

static bool ZephyrFsFile_Delete(struct SolidSyslogFile* base, const char* path)
{
    (void) base;
    int result = fs_unlink(path);
    /* The contract counts an absent path as removed. */
    return (result == 0) || (result == -ENOENT);
}
