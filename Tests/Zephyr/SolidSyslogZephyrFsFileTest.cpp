#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

#include <cerrno>

#include "ErrorHandlerFake.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogFile.h"
#include "SolidSyslogFileCategories.h"
#include "SolidSyslogFileErrors.h"
#include "SolidSyslogNullFile.h"
#include "SolidSyslogPrival.h"
#include "SolidSyslogZephyrFsFile.h"
#include "SolidSyslogZephyrFsFileErrors.h"
#include "ZephyrFsFake.h"

#include <zephyr/fs/fs.h>

// Asserts the call raised exactly the File fault naming this operation, with
// the negative errno Zephyr answered behind it.
#define CHECK_FAILURE_REPORTED_WITH_CODE(code, zephyrError) \
    CHECK_ERROR_REPORTED_ONCE_WITH_NATIVE_CODE(             \
        SOLIDSYSLOG_SEVERITY_ERROR,                         \
        &SolidSyslogZephyrFsFileErrorSource,                \
        SOLIDSYSLOG_CAT_FILE_IO_FAILED,                     \
        code,                                               \
        zephyrError                                         \
    )

// Asserts the call raised exactly the File fault naming this operation, with
// no code behind it.
#define CHECK_FAILURE_REPORTED_ALONE(code)   \
    CHECK_ERROR_REPORTED_ONCE(               \
        SOLIDSYSLOG_SEVERITY_ERROR,          \
        &SolidSyslogZephyrFsFileErrorSource, \
        SOLIDSYSLOG_CAT_FILE_IO_FAILED,      \
        code                                 \
    )

// clang-format off
TEST_GROUP(SolidSyslogZephyrFsFile)
{
    struct SolidSyslogFile* file = nullptr;

    void setup() override
    {
        ZephyrFsFake_Reset();
        file = SolidSyslogZephyrFsFile_Create();
    }

    void teardown() override
    {
        SolidSyslogZephyrFsFile_Destroy(file);
    }
};

// clang-format on

TEST(SolidSyslogZephyrFsFile, IsOpenIsFalseAfterCreate)
{
    CHECK_FALSE(SolidSyslogFile_IsOpen(file));
}

TEST(SolidSyslogZephyrFsFile, OpenSucceeds)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    CHECK_TRUE(SolidSyslogFile_IsOpen(file));
}

TEST(SolidSyslogZephyrFsFile, OpenPassesThePathAndAsksToReadWriteAndCreate)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/records.log"));

    CALLED_FAKE(ZephyrFsFake_Open, ONCE);
    STRCMP_EQUAL("/lfs/records.log", ZephyrFsFake_LastOpenPath());
    LONGS_EQUAL(FS_O_RDWR | FS_O_CREATE, ZephyrFsFake_LastOpenFlags());
}

TEST(SolidSyslogZephyrFsFile, OpenThatFailsLeavesTheFileClosed)
{
    ZephyrFsFake_SetOpenResult(-ENOSPC);

    CHECK_FALSE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    CHECK_FALSE(SolidSyslogFile_IsOpen(file));
}

TEST(SolidSyslogZephyrFsFile, OpenThatFailsReportsTheFailedOpenAndItsCode)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetOpenResult(-ENOSPC);

    SolidSyslogFile_Open(file, "/lfs/test.log");

    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_OPEN_FAILED, -ENOSPC);
}

TEST(SolidSyslogZephyrFsFile, CloseClosesTheOpenFile)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    SolidSyslogFile_Close(file);

    CHECK_FALSE(SolidSyslogFile_IsOpen(file));
    CALLED_FAKE(ZephyrFsFake_Close, ONCE);
}

TEST(SolidSyslogZephyrFsFile, CloseThatFailsReportsTheFailedCloseAndItsCode)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetCloseResult(-EIO);

    SolidSyslogFile_Close(file);

    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_CLOSE_FAILED, -EIO);
}

// Zephyr leaves a handle open when its close fails, so a second close would
// reach the filesystem again.
TEST(SolidSyslogZephyrFsFile, AClosedFileIsNotClosedAgain)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ZephyrFsFake_SetCloseResult(-EIO);
    SolidSyslogFile_Close(file);

    SolidSyslogFile_Close(file);

    CALLED_FAKE(ZephyrFsFake_Close, ONCE);
}

// Zephyr refuses to open a handle it still counts as open, and it counts one
// whose close failed as open.
TEST(SolidSyslogZephyrFsFile, AFileOpensAgainAfterACloseThatFailed)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ZephyrFsFake_SetCloseResult(-EIO);
    SolidSyslogFile_Close(file);

    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
}

TEST(SolidSyslogZephyrFsFile, ReadReturnsTheBytesRequested)
{
    const unsigned char stored[] = {'a', 'b', 'c'};
    unsigned char into[3] = {};
    ZephyrFsFake_SetContent(stored, sizeof(stored));
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    CHECK_TRUE(SolidSyslogFile_Read(file, into, sizeof(into)));

    MEMCMP_EQUAL(stored, into, sizeof(stored));
}

TEST(SolidSyslogZephyrFsFile, ReadFailsWhenFewerBytesAreAvailable)
{
    const unsigned char stored[] = {'a', 'b'};
    unsigned char into[3] = {};
    ZephyrFsFake_SetContent(stored, sizeof(stored));
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    CHECK_FALSE(SolidSyslogFile_Read(file, into, sizeof(into)));
}

TEST(SolidSyslogZephyrFsFile, ReadThatFailsReportsTheFailedReadAndItsCode)
{
    unsigned char into[3] = {};
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetReadResult(-EIO);

    CHECK_FALSE(SolidSyslogFile_Read(file, into, sizeof(into)));

    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_READ_FAILED, -EIO);
}

TEST(SolidSyslogZephyrFsFile, AShortReadReportsNothing)
{
    const unsigned char stored[] = {'a', 'b'};
    unsigned char into[3] = {};
    ZephyrFsFake_SetContent(stored, sizeof(stored));
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogFile_Read(file, into, sizeof(into));

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogZephyrFsFile, WriteHandsZephyrTheBytes)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    CHECK_TRUE(SolidSyslogFile_Write(file, record, sizeof(record)));

    LONGS_EQUAL(sizeof(record), ZephyrFsFake_LastWriteCount());
    MEMCMP_EQUAL(record, ZephyrFsFake_LastWriteBytes(), sizeof(record));
}

TEST(SolidSyslogZephyrFsFile, WriteCommitsBeforeReportingSuccess)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    CHECK_TRUE(SolidSyslogFile_Write(file, record, sizeof(record)));

    CALLED_FAKE(ZephyrFsFake_Sync, ONCE);
}

TEST(SolidSyslogZephyrFsFile, WriteFailsWhenTheSyncFails)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    ZephyrFsFake_SetSyncResult(-EIO);
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    CHECK_FALSE(SolidSyslogFile_Write(file, record, sizeof(record)));
}

TEST(SolidSyslogZephyrFsFile, SyncThatFailsReportsTheFailedSyncAndItsCode)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetSyncResult(-EIO);

    SolidSyslogFile_Write(file, record, sizeof(record));

    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_SYNC_FAILED, -EIO);
}

TEST(SolidSyslogZephyrFsFile, WriteFailsWhenFewerBytesAreAccepted)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    ZephyrFsFake_SetWriteResult(2);
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    CHECK_FALSE(SolidSyslogFile_Write(file, record, sizeof(record)));
}

TEST(SolidSyslogZephyrFsFile, WriteThatFailsReportsTheFailedWriteAndItsCode)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetWriteResult(-ENOSPC);

    SolidSyslogFile_Write(file, record, sizeof(record));

    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_WRITE_FAILED, -ENOSPC);
}

TEST(SolidSyslogZephyrFsFile, AShortWriteReportsTheFailedWriteAlone)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetWriteResult(2);

    SolidSyslogFile_Write(file, record, sizeof(record));

    CHECK_FAILURE_REPORTED_ALONE(SOLIDSYSLOG_FILE_ERROR_WRITE_FAILED);
}

TEST(SolidSyslogZephyrFsFile, AWriteThatFailsIsNotSynced)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    ZephyrFsFake_SetWriteResult(-ENOSPC);
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    SolidSyslogFile_Write(file, record, sizeof(record));

    CALLED_FAKE(ZephyrFsFake_Sync, NEVER);
}

TEST(SolidSyslogZephyrFsFile, AWriteLeavesTheFileOpen)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    CHECK_TRUE(SolidSyslogFile_Write(file, record, sizeof(record)));

    CHECK_TRUE(SolidSyslogFile_IsOpen(file));
    CALLED_FAKE(ZephyrFsFake_Close, NEVER);
    CALLED_FAKE(ZephyrFsFake_Open, ONCE);
}

TEST(SolidSyslogZephyrFsFile, SeekToPositionsFromTheStart)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    SolidSyslogFile_SeekTo(file, 128);

    LONGS_EQUAL(128, ZephyrFsFake_LastSeekOffset());
    LONGS_EQUAL(FS_SEEK_SET, ZephyrFsFake_LastSeekWhence());
    CALLED_FAKE(ZephyrFsFake_Seek, ONCE);
}

TEST(SolidSyslogZephyrFsFile, SeekToThatFailsReportsTheFailedSeekAndItsCode)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetSeekResult(-EINVAL);

    SolidSyslogFile_SeekTo(file, 128);

    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_SEEK_FAILED, -EINVAL);
}

// Zephyr has no call for an open file's length, so the file is sought to its
// end and asked where that is.
TEST(SolidSyslogZephyrFsFile, SizeReportsTheFileLength)
{
    const unsigned char stored[5] = {};
    size_t size = 0U;
    ZephyrFsFake_SetContent(stored, sizeof(stored));
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    CHECK_TRUE(SolidSyslogFile_Size(file, &size));

    LONGS_EQUAL(sizeof(stored), size);
    LONGS_EQUAL(0, ZephyrFsFake_LastSeekOffset());
    LONGS_EQUAL(FS_SEEK_END, ZephyrFsFake_LastSeekWhence());
}

TEST(SolidSyslogZephyrFsFile, SizeFailsWhenTheSeekFails)
{
    const unsigned char stored[5] = {};
    size_t size = 99U;
    ZephyrFsFake_SetContent(stored, sizeof(stored));
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetSeekResult(-EIO);

    CHECK_FALSE(SolidSyslogFile_Size(file, &size));

    LONGS_EQUAL(0, size);
    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_SIZE_FAILED, -EIO);
}

TEST(SolidSyslogZephyrFsFile, SizeFailsWhenThePositionCannotBeRead)
{
    size_t size = 99U;
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetTellResult(-ENOTSUP);

    CHECK_FALSE(SolidSyslogFile_Size(file, &size));

    LONGS_EQUAL(0, size);
    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_SIZE_FAILED, -ENOTSUP);
}

TEST(SolidSyslogZephyrFsFile, TruncateEmptiesTheFileAndLeavesItOpen)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    SolidSyslogFile_Truncate(file);

    CALLED_FAKE(ZephyrFsFake_Truncate, ONCE);
    LONGS_EQUAL(0, ZephyrFsFake_LastTruncateLength());
    CHECK_TRUE(SolidSyslogFile_IsOpen(file));
}

TEST(SolidSyslogZephyrFsFile, TruncateLeavesThePositionAtTheStart)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    SolidSyslogFile_SeekTo(file, 128);

    SolidSyslogFile_Truncate(file);

    LONGS_EQUAL(0, ZephyrFsFake_LastSeekOffset());
    LONGS_EQUAL(FS_SEEK_SET, ZephyrFsFake_LastSeekWhence());
    CALLED_FAKE(ZephyrFsFake_Seek, TWICE);
}

TEST(SolidSyslogZephyrFsFile, TruncateThatFailsReportsTheFailedTruncateAndItsCode)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetTruncateResult(-EIO);

    SolidSyslogFile_Truncate(file);

    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_TRUNCATE_FAILED, -EIO);
}

TEST(SolidSyslogZephyrFsFile, TruncateWhoseSeekFailsReportsTheFailedTruncateAndItsCode)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetSeekResult(-EINVAL);

    SolidSyslogFile_Truncate(file);

    CHECK_FAILURE_REPORTED_WITH_CODE(SOLIDSYSLOG_FILE_ERROR_TRUNCATE_FAILED, -EINVAL);
}

TEST(SolidSyslogZephyrFsFile, ExistsAsksZephyrAboutThePath)
{
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/lfs/there.log"));

    STRCMP_EQUAL("/lfs/there.log", ZephyrFsFake_LastStatPath());
}

TEST(SolidSyslogZephyrFsFile, ExistsIsFalseWhenThePathIsAbsent)
{
    ErrorHandlerFake_Install(nullptr);
    ZephyrFsFake_SetStatResult(-ENOENT);

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/lfs/absent.log"));

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogZephyrFsFile, DeleteRemovesThePath)
{
    CHECK_TRUE(SolidSyslogFile_Delete(file, "/lfs/old.log"));

    STRCMP_EQUAL("/lfs/old.log", ZephyrFsFake_LastUnlinkPath());
}

TEST(SolidSyslogZephyrFsFile, DeleteFailsOnAnError)
{
    ZephyrFsFake_SetUnlinkResult(-EIO);

    CHECK_FALSE(SolidSyslogFile_Delete(file, "/lfs/old.log"));
}

TEST(SolidSyslogZephyrFsFile, DeleteSucceedsWhenThePathWasAlreadyAbsent)
{
    ZephyrFsFake_SetUnlinkResult(-ENOENT);

    CHECK_TRUE(SolidSyslogFile_Delete(file, "/lfs/absent.log"));
}

TEST(SolidSyslogZephyrFsFile, DestroyClosesAFileLeftOpen)
{
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    SolidSyslogZephyrFsFile_Destroy(file);

    CALLED_FAKE(ZephyrFsFake_Close, ONCE);
    /* The group's teardown destroys again; the slot is already free and the
       handle already carries the Null vtable, so that is a safe no-op. */
    file = SolidSyslogNullFile_Get();
}

TEST(SolidSyslogZephyrFsFile, ADestroyedFileNoLongerReachesZephyr)
{
    SolidSyslogZephyrFsFile_Destroy(file);

    CHECK_FALSE(SolidSyslogFile_Open(file, "/lfs/test.log"));
    file = SolidSyslogZephyrFsFile_Create();

    CALLED_FAKE(ZephyrFsFake_Open, NEVER);
}

TEST(SolidSyslogZephyrFsFile, CallsThatSucceedReportNothing)
{
    const unsigned char record[] = {'r', 'e', 'c'};
    unsigned char into[3] = {};
    ZephyrFsFake_SetContent(record, sizeof(record));
    ErrorHandlerFake_Install(nullptr);
    CHECK_TRUE(SolidSyslogFile_Open(file, "/lfs/test.log"));

    size_t size = 0U;
    SolidSyslogFile_Write(file, record, sizeof(record));
    SolidSyslogFile_Size(file, &size);
    SolidSyslogFile_SeekTo(file, 0);
    SolidSyslogFile_Read(file, into, sizeof(into));
    SolidSyslogFile_Truncate(file);
    SolidSyslogFile_Close(file);

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogZephyrFsFile, TheErrorSourceNamesItsDetailsThroughFileErrors)
{
    CHECK(SolidSyslogFileErrors_Name == SolidSyslogZephyrFsFileErrorSource.DetailName);
}
