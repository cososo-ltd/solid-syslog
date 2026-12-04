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
