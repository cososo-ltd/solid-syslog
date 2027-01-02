/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogFileBlockDevice.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogBlockDeviceDefinition.h"
#include "SolidSyslogError.h"
#include "SolidSyslogFile.h"
#include "SolidSyslogFileBlockDeviceErrors.h"
#include "SolidSyslogFileBlockDevicePrivate.h"
#include "SolidSyslogFormatter.h"
#include "SolidSyslogNullBlockDevice.h"
#include "SolidSyslogTunables.h"

const struct SolidSyslogErrorSource SolidSyslogFileBlockDeviceErrorSource = {
    "FileBlockDevice",
    SolidSyslogFileBlockDeviceErrors_Name
};

struct SolidSyslogFile;

static const char FILE_EXTENSION[] = ".log";

enum
{
    SEQUENCE_DIGITS = 2U,
    FILENAME_SUFFIX = (size_t) SEQUENCE_DIGITS + sizeof(FILE_EXTENSION) - 1U,
    MAX_PREFIX_LENGTH = (size_t) SOLIDSYSLOG_MAX_PATH_SIZE - (size_t) FILENAME_SUFFIX - 1U,
    /* Two-digit on-disk sequence - only indices 00 to 99 can be represented
     * uniquely. Without the guard below, a wide blockIndex would be narrowed
     * to uint8_t and alias an existing block (256 -> 00). */
    BLOCK_COUNT = 100U
};

static inline bool FileBlockDevice_IsValidBlockIndex(size_t blockIndex)
{
    return blockIndex < (size_t) BLOCK_COUNT;
}

/* vtable - forward-declared because SolidSyslogFileBlockDevice_Initialise wires them before their definitions */
static bool FileBlockDevice_Acquire(struct SolidSyslogBlockDevice* base, size_t blockIndex);
static bool FileBlockDevice_Dispose(struct SolidSyslogBlockDevice* base, size_t blockIndex);
static bool FileBlockDevice_Exists(struct SolidSyslogBlockDevice* base, size_t blockIndex);
// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: blockIndex / offset are positional, distinct semantics
static bool FileBlockDevice_Read(
    struct SolidSyslogBlockDevice* base,
    size_t blockIndex,
    size_t offset,
    void* buf,
    size_t count
);
// NOLINTEND(bugprone-easily-swappable-parameters)
static bool FileBlockDevice_Append(
    struct SolidSyslogBlockDevice* base,
    size_t blockIndex,
    const void* buf,
    size_t count
);
// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: blockIndex / offset are positional, distinct semantics
static bool FileBlockDevice_WriteAt(
    struct SolidSyslogBlockDevice* base,
    size_t blockIndex,
    size_t offset,
    const void* buf,
    size_t count
);
// NOLINTEND(bugprone-easily-swappable-parameters)
static bool FileBlockDevice_Size(struct SolidSyslogBlockDevice* base, size_t blockIndex, size_t* size);
static size_t FileBlockDevice_GetBlockSize(struct SolidSyslogBlockDevice* base);
static size_t FileBlockDevice_GetBlockCount(struct SolidSyslogBlockDevice* base);

static inline struct SolidSyslogFileBlockDevice* FileBlockDevice_SelfFromBase(struct SolidSyslogBlockDevice* base);
static inline void FileBlockDevice_CloseIfOpen(struct OpenHandle* handle);

void SolidSyslogFileBlockDevice_Initialise(
    struct SolidSyslogBlockDevice* base,
    struct SolidSyslogFile* file,
    const char* pathPrefix,
    size_t blockSize
)
{
    struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);
    self->Base.Acquire = FileBlockDevice_Acquire;
    self->Base.Dispose = FileBlockDevice_Dispose;
    self->Base.Exists = FileBlockDevice_Exists;
    self->Base.Read = FileBlockDevice_Read;
    self->Base.Append = FileBlockDevice_Append;
    self->Base.WriteAt = FileBlockDevice_WriteAt;
    self->Base.Size = FileBlockDevice_Size;
    self->Base.GetBlockSize = FileBlockDevice_GetBlockSize;
    self->Base.GetBlockCount = FileBlockDevice_GetBlockCount;
    self->Handle = (struct OpenHandle) {.File = file, .BlockIndex = 0, .IsOpen = false};
    self->PathPrefix = pathPrefix;
    self->BlockSize = blockSize;
}

void SolidSyslogFileBlockDevice_Cleanup(struct SolidSyslogBlockDevice* base)
{
    /* Close the cached file handle while we can still see it; then overwrite the
     * abstract base with the shared NullBlockDevice vtable so use-after-destroy is
     * a safe no-op rather than a NULL-fn-pointer crash. Derived fields are private
     * to this TU; the next SolidSyslogFileBlockDevice_Initialise overwrites them. */
    struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);
    FileBlockDevice_CloseIfOpen(&self->Handle);
    *base = *SolidSyslogNullBlockDevice_Get();
}

static inline struct SolidSyslogFileBlockDevice* FileBlockDevice_SelfFromBase(struct SolidSyslogBlockDevice* base)
{
    return (struct SolidSyslogFileBlockDevice*) base;
}

static inline void FileBlockDevice_CloseIfOpen(struct OpenHandle* handle)
{
    if (handle->IsOpen)
    {
        SolidSyslogFile_Close(handle->File);
        handle->IsOpen = false;
    }
}

static bool FileBlockDevice_EnsureHandleOpenOnBlock(
    struct OpenHandle* handle,
    const struct SolidSyslogFileBlockDevice* self,
    size_t blockIndex
);
static bool FileBlockDevice_OpenHandleOnBlock(
    struct OpenHandle* handle,
    const struct SolidSyslogFileBlockDevice* self,
    size_t blockIndex
);
static inline const char* FileBlockDevice_FormatBlockFilename(
    const struct SolidSyslogFileBlockDevice* self,
    SolidSyslogFormatterStorage* storage,
    size_t blockIndex
);

static bool FileBlockDevice_Acquire(struct SolidSyslogBlockDevice* base, size_t blockIndex)
{
    bool ready = false;

    if (FileBlockDevice_IsValidBlockIndex(blockIndex))
    {
        struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);
        ready = FileBlockDevice_EnsureHandleOpenOnBlock(&self->Handle, self, blockIndex);

        if (ready)
        {
            SolidSyslogFile_Truncate(self->Handle.File);
        }
    }

    return ready;
}

static inline bool FileBlockDevice_IsHandleAlreadyOpenOnBlock(
    const struct OpenHandle* handle,
    bool underlyingFileIsOpen,
    size_t blockIndex
)
{
    return handle->IsOpen && underlyingFileIsOpen && (handle->BlockIndex == blockIndex);
}

static bool FileBlockDevice_EnsureHandleOpenOnBlock(
    struct OpenHandle* handle,
    const struct SolidSyslogFileBlockDevice* self,
    size_t blockIndex
)
{
    bool underlyingFileIsOpen = SolidSyslogFile_IsOpen(handle->File);
    bool ready = FileBlockDevice_IsHandleAlreadyOpenOnBlock(handle, underlyingFileIsOpen, blockIndex);

    if (!ready)
    {
        ready = FileBlockDevice_OpenHandleOnBlock(handle, self, blockIndex);
    }

    return ready;
}

static bool FileBlockDevice_OpenHandleOnBlock(
    struct OpenHandle* handle,
    const struct SolidSyslogFileBlockDevice* self,
    size_t blockIndex
)
{
    if (SolidSyslogFile_IsOpen(handle->File))
    {
        SolidSyslogFile_Close(handle->File);
    }
    handle->IsOpen = false;

    SolidSyslogFormatterStorage nameStorage[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_PATH_SIZE)];
    const char* name = FileBlockDevice_FormatBlockFilename(self, nameStorage, blockIndex);

    bool opened = SolidSyslogFile_Open(handle->File, name);

    if (opened)
    {
        handle->BlockIndex = blockIndex;
        handle->IsOpen = true;
    }

    return opened;
}

static inline const char* FileBlockDevice_FormatBlockFilename(
    const struct SolidSyslogFileBlockDevice* self,
    SolidSyslogFormatterStorage* storage,
    size_t blockIndex
)
{
    struct SolidSyslogFormatter* formatter = SolidSyslogFormatter_Create(storage, SOLIDSYSLOG_MAX_PATH_SIZE);

    SolidSyslogFormatter_BoundedString(formatter, self->PathPrefix, MAX_PREFIX_LENGTH);
    SolidSyslogFormatter_TwoDigit(formatter, (uint8_t) blockIndex);
    SolidSyslogFormatter_BoundedString(formatter, FILE_EXTENSION, sizeof(FILE_EXTENSION) - 1U);

    return SolidSyslogFormatter_AsFormattedBuffer(formatter);
}

static inline void FileBlockDevice_CloseIfHoldingBlock(struct OpenHandle* handle, size_t blockIndex);

static bool FileBlockDevice_Dispose(struct SolidSyslogBlockDevice* base, size_t blockIndex)
{
    bool disposed = false;

    if (FileBlockDevice_IsValidBlockIndex(blockIndex))
    {
        struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);

        FileBlockDevice_CloseIfHoldingBlock(&self->Handle, blockIndex);

        SolidSyslogFormatterStorage nameStorage[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_PATH_SIZE)];
        const char* name = FileBlockDevice_FormatBlockFilename(self, nameStorage, blockIndex);
        disposed = SolidSyslogFile_Delete(self->Handle.File, name);
    }

    return disposed;
}

static inline void FileBlockDevice_CloseIfHoldingBlock(struct OpenHandle* handle, size_t blockIndex)
{
    if (handle->IsOpen && (handle->BlockIndex == blockIndex))
    {
        SolidSyslogFile_Close(handle->File);
        handle->IsOpen = false;
    }
}

static bool FileBlockDevice_Exists(struct SolidSyslogBlockDevice* base, size_t blockIndex)
{
    bool exists = false;

    if (FileBlockDevice_IsValidBlockIndex(blockIndex))
    {
        struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);
        SolidSyslogFormatterStorage nameStorage[SOLIDSYSLOG_FORMATTER_STORAGE_SIZE(SOLIDSYSLOG_MAX_PATH_SIZE)];
        const char* name = FileBlockDevice_FormatBlockFilename(self, nameStorage, blockIndex);
        exists = SolidSyslogFile_Exists(self->Handle.File, name);
    }

    return exists;
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: blockIndex / offset are positional, distinct semantics
static bool FileBlockDevice_Read(
    struct SolidSyslogBlockDevice* base,
    size_t blockIndex,
    size_t offset,
    void* buf,
    size_t count
)
{
    bool read = false;

    if (FileBlockDevice_IsValidBlockIndex(blockIndex))
    {
        struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);
        if (FileBlockDevice_EnsureHandleOpenOnBlock(&self->Handle, self, blockIndex))
        {
            SolidSyslogFile_SeekTo(self->Handle.File, offset);
            read = SolidSyslogFile_Read(self->Handle.File, buf, count);
        }
    }

    return read;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

static bool FileBlockDevice_Append(
    struct SolidSyslogBlockDevice* base,
    size_t blockIndex,
    const void* buf,
    size_t count
)
{
    bool written = false;

    if (FileBlockDevice_IsValidBlockIndex(blockIndex))
    {
        struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);
        if (FileBlockDevice_EnsureHandleOpenOnBlock(&self->Handle, self, blockIndex))
        {
            size_t end = 0U;
            if (SolidSyslogFile_Size(self->Handle.File, &end))
            {
                SolidSyslogFile_SeekTo(self->Handle.File, end);
                written = SolidSyslogFile_Write(self->Handle.File, buf, count);
            }
        }
    }

    return written;
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- vtable signature: blockIndex / offset are positional, distinct semantics
static bool FileBlockDevice_WriteAt(
    struct SolidSyslogBlockDevice* base,
    size_t blockIndex,
    size_t offset,
    const void* buf,
    size_t count
)
{
    bool written = false;

    if (FileBlockDevice_IsValidBlockIndex(blockIndex))
    {
        struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);
        if (FileBlockDevice_EnsureHandleOpenOnBlock(&self->Handle, self, blockIndex))
        {
            SolidSyslogFile_SeekTo(self->Handle.File, offset);
            written = SolidSyslogFile_Write(self->Handle.File, buf, count);
        }
    }

    return written;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

static bool FileBlockDevice_Size(struct SolidSyslogBlockDevice* base, size_t blockIndex, size_t* size)
{
    bool known = false;
    *size = 0U;

    if (FileBlockDevice_IsValidBlockIndex(blockIndex))
    {
        struct SolidSyslogFileBlockDevice* self = FileBlockDevice_SelfFromBase(base);
        known = FileBlockDevice_EnsureHandleOpenOnBlock(&self->Handle, self, blockIndex);

        if (known)
        {
            known = SolidSyslogFile_Size(self->Handle.File, size);
        }
    }

    return known;
}

static size_t FileBlockDevice_GetBlockSize(struct SolidSyslogBlockDevice* base)
{
    return FileBlockDevice_SelfFromBase(base)->BlockSize;
}

static size_t FileBlockDevice_GetBlockCount(struct SolidSyslogBlockDevice* base)
{
    (void) base;
    return BLOCK_COUNT;
}
