#include "ZephyrFsFake.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/fs/fs.h>

enum
{
    FS_FAKE_PATH_BYTES = 256,
    FS_FAKE_WRITE_BYTES = 256
};

/* Only its address is used, to mark a handle as open. */
static const char fsFakeMount = '\0';

static unsigned fsFakeOpenCount;
static char fsFakeOpenPath[FS_FAKE_PATH_BYTES];
static int fsFakeOpenFlags;
static int fsFakeOpenResult;
static unsigned fsFakeCloseCount;
static int fsFakeCloseResult;
static const void* fsFakeContent;
static size_t fsFakeContentCount;
static int fsFakeReadResult;
static unsigned fsFakeWriteCount;
static uint8_t fsFakeWritten[FS_FAKE_WRITE_BYTES];
static size_t fsFakeWrittenCount;
static int fsFakeWriteResult;
static bool fsFakeWriteResultIsSet;
static unsigned fsFakeSyncCount;
static int fsFakeSyncResult;
static unsigned fsFakeSeekCount;
static long fsFakeSeekOffset;
static int fsFakeSeekWhence;
static int fsFakeSeekResult;
static long fsFakePosition;
static int fsFakeTellResult;
static unsigned fsFakeTruncateCount;
static long fsFakeTruncateLength;
static int fsFakeTruncateResult;
static char fsFakeStatPath[FS_FAKE_PATH_BYTES];
static int fsFakeStatResult;
static char fsFakeUnlinkPath[FS_FAKE_PATH_BYTES];
static int fsFakeUnlinkResult;

static void KeepPath(char* into, const char* path);
static bool IsOpen(const struct fs_file_t* zfp);

void ZephyrFsFake_Reset(void)
{
    fsFakeOpenCount = 0;
    fsFakeOpenPath[0] = '\0';
    fsFakeOpenFlags = 0;
    fsFakeOpenResult = 0;
    fsFakeCloseCount = 0;
    fsFakeCloseResult = 0;
    fsFakeContent = NULL;
    fsFakeContentCount = 0;
    fsFakeReadResult = 0;
    fsFakeWriteCount = 0;
    fsFakeWrittenCount = 0;
    fsFakeWriteResult = 0;
    fsFakeWriteResultIsSet = false;
    fsFakeSyncCount = 0;
    fsFakeSyncResult = 0;
    fsFakeSeekCount = 0;
    fsFakeSeekOffset = 0;
    fsFakeSeekWhence = 0;
    fsFakeSeekResult = 0;
    fsFakePosition = 0;
    fsFakeTellResult = 0;
    fsFakeTruncateCount = 0;
    fsFakeTruncateLength = 0;
    fsFakeTruncateResult = 0;
    fsFakeStatPath[0] = '\0';
    fsFakeStatResult = 0;
    fsFakeUnlinkPath[0] = '\0';
    fsFakeUnlinkResult = 0;
}

unsigned ZephyrFsFake_OpenCallCount(void)
{
    return fsFakeOpenCount;
}

const char* ZephyrFsFake_LastOpenPath(void)
{
    return fsFakeOpenPath;
}

int ZephyrFsFake_LastOpenFlags(void)
{
    return fsFakeOpenFlags;
}

void ZephyrFsFake_SetOpenResult(int result)
{
    fsFakeOpenResult = result;
}

unsigned ZephyrFsFake_CloseCallCount(void)
{
    return fsFakeCloseCount;
}

void ZephyrFsFake_SetCloseResult(int result)
{
    fsFakeCloseResult = result;
}

void ZephyrFsFake_SetContent(const void* bytes, size_t count)
{
    fsFakeContent = bytes;
    fsFakeContentCount = count;
}

void ZephyrFsFake_SetReadResult(int result)
{
    fsFakeReadResult = result;
}

unsigned ZephyrFsFake_WriteCallCount(void)
{
    return fsFakeWriteCount;
}

const void* ZephyrFsFake_LastWriteBytes(void)
{
    return fsFakeWritten;
}

size_t ZephyrFsFake_LastWriteCount(void)
{
    return fsFakeWrittenCount;
}

void ZephyrFsFake_SetWriteResult(int result)
{
    fsFakeWriteResult = result;
    fsFakeWriteResultIsSet = true;
}

unsigned ZephyrFsFake_SyncCallCount(void)
{
    return fsFakeSyncCount;
}

void ZephyrFsFake_SetSyncResult(int result)
{
    fsFakeSyncResult = result;
}

unsigned ZephyrFsFake_SeekCallCount(void)
{
    return fsFakeSeekCount;
}

long ZephyrFsFake_LastSeekOffset(void)
{
    return fsFakeSeekOffset;
}

int ZephyrFsFake_LastSeekWhence(void)
{
    return fsFakeSeekWhence;
}

void ZephyrFsFake_SetSeekResult(int result)
{
    fsFakeSeekResult = result;
}

void ZephyrFsFake_SetTellResult(int result)
{
    fsFakeTellResult = result;
}

unsigned ZephyrFsFake_TruncateCallCount(void)
{
    return fsFakeTruncateCount;
}

long ZephyrFsFake_LastTruncateLength(void)
{
    return fsFakeTruncateLength;
}

void ZephyrFsFake_SetTruncateResult(int result)
{
    fsFakeTruncateResult = result;
}

const char* ZephyrFsFake_LastStatPath(void)
{
    return fsFakeStatPath;
}

void ZephyrFsFake_SetStatResult(int result)
{
    fsFakeStatResult = result;
}

const char* ZephyrFsFake_LastUnlinkPath(void)
{
    return fsFakeUnlinkPath;
}

void ZephyrFsFake_SetUnlinkResult(int result)
{
    fsFakeUnlinkResult = result;
}

static void KeepPath(char* into, const char* path)
{
    size_t length = strlen(path);
    if (length >= (size_t) FS_FAKE_PATH_BYTES)
    {
        length = (size_t) FS_FAKE_PATH_BYTES - 1U;
    }
    (void) memcpy(into, path, length);
    into[length] = '\0';
}

static bool IsOpen(const struct fs_file_t* zfp)
{
    return zfp->mp != NULL;
}

void fs_file_t_init(struct fs_file_t* zfp)
{
    zfp->filep = NULL;
    zfp->mp = NULL;
    zfp->flags = 0;
}

int fs_open(struct fs_file_t* zfp, const char* file_name, fs_mode_t flags)
{
    int result = -EBUSY;
    if (!IsOpen(zfp))
    {
        fsFakeOpenCount++;
        KeepPath(fsFakeOpenPath, file_name);
        fsFakeOpenFlags = (int) flags;
        fsFakePosition = 0;
        result = fsFakeOpenResult;
        if (result == 0)
        {
            zfp->mp = (const struct fs_mount_t*) &fsFakeMount;
        }
    }
    return result;
}

int fs_close(struct fs_file_t* zfp)
{
    int result = 0;
    if (IsOpen(zfp))
    {
        fsFakeCloseCount++;
        result = fsFakeCloseResult;
        if (result == 0)
        {
            zfp->mp = NULL;
        }
    }
    return result;
}

// cppcheck-suppress constParameterPointer -- the signature is Zephyr's, which this fakes.
ssize_t fs_read(struct fs_file_t* zfp, void* ptr, size_t size)
{
    ssize_t result = -EBADF;
    if (IsOpen(zfp))
    {
        result = fsFakeReadResult;
        if (result == 0)
        {
            size_t count = (size < fsFakeContentCount) ? size : fsFakeContentCount;
            if (count > 0U)
            {
                (void) memcpy(ptr, fsFakeContent, count);
            }
            result = (ssize_t) count;
        }
    }
    return result;
}

// cppcheck-suppress constParameterPointer -- the signature is Zephyr's, which this fakes.
ssize_t fs_write(struct fs_file_t* zfp, const void* ptr, size_t size)
{
    ssize_t result = -EBADF;
    if (IsOpen(zfp))
    {
        fsFakeWriteCount++;
        fsFakeWrittenCount = (size < (size_t) FS_FAKE_WRITE_BYTES) ? size : (size_t) FS_FAKE_WRITE_BYTES;
        (void) memcpy(fsFakeWritten, ptr, fsFakeWrittenCount);
        result = fsFakeWriteResultIsSet ? (ssize_t) fsFakeWriteResult : (ssize_t) size;
    }
    return result;
}

// cppcheck-suppress constParameterPointer -- the signature is Zephyr's, which this fakes.
int fs_sync(struct fs_file_t* zfp)
{
    int result = -EBADF;
    if (IsOpen(zfp))
    {
        fsFakeSyncCount++;
        result = fsFakeSyncResult;
    }
    return result;
}

// cppcheck-suppress constParameterPointer -- the signature is Zephyr's, which this fakes.
int fs_seek(struct fs_file_t* zfp, off_t offset, int whence)
{
    int result = -EBADF;
    if (IsOpen(zfp))
    {
        fsFakeSeekCount++;
        fsFakeSeekOffset = (long) offset;
        fsFakeSeekWhence = whence;
        result = fsFakeSeekResult;
        if (result == 0)
        {
            fsFakePosition = (whence == FS_SEEK_END) ? (long) fsFakeContentCount + (long) offset : (long) offset;
        }
    }
    return result;
}

// cppcheck-suppress constParameterPointer -- the signature is Zephyr's, which this fakes.
off_t fs_tell(struct fs_file_t* zfp)
{
    off_t result = -EBADF;
    if (IsOpen(zfp))
    {
        result = (fsFakeTellResult != 0) ? (off_t) fsFakeTellResult : (off_t) fsFakePosition;
    }
    return result;
}

// cppcheck-suppress constParameterPointer -- the signature is Zephyr's, which this fakes.
int fs_truncate(struct fs_file_t* zfp, off_t length)
{
    int result = -EBADF;
    if (IsOpen(zfp))
    {
        fsFakeTruncateCount++;
        fsFakeTruncateLength = (long) length;
        result = fsFakeTruncateResult;
    }
    return result;
}

int fs_stat(const char* path, struct fs_dirent* entry)
{
    (void) entry;
    KeepPath(fsFakeStatPath, path);
    return fsFakeStatResult;
}

int fs_unlink(const char* path)
{
    KeepPath(fsFakeUnlinkPath, path);
    return fsFakeUnlinkResult;
}
