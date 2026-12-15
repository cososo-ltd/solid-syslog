#include <stdint.h>
#include <stdio.h>
#include <cstring>

#include "BlockDeviceFake.h"
#include "DiscardPolicyAnswer.h"
#include "CppUTest/TestHarness.h"
#include "SolidSyslogBlockDevice.h"
#include "SolidSyslogBlockStore.h"
#include "SolidSyslogBlockStoreErrors.h"
#include "SolidSyslogCrc16Policy.h"
#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogFile.h"
#include "SolidSyslogFileBlockDevice.h"
#include "SolidSyslogNullBlockDevice.h"
#include "SolidSyslogNullStore.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogStore.h"
#include "SolidSyslogStoreDefinition.h"
#include "SolidSyslogTunables.h"
#include "ErrorHandlerFake.h"
#include "SolidSyslogStoreCategories.h"
#include "FileFake.h"
#include "TestUtils.h"

extern "C"
{
#include "SolidSyslogBlockSequencePrivate.h"
#include "SolidSyslogNullSecurityPolicy.h"
#include "SolidSyslogRecordStorePrivate.h"
}

using namespace CososoTesting;

static const char* const TEST_PATH_PREFIX = "/tmp/test_store";
static const char* const TEST_DATA = "hello";
static const size_t TEST_DATA_LEN = 5;

#define CHECK_STORE_FROZEN(failedOperation) \
    CHECK_ERROR_REPORTED_ONCE(              \
        SOLIDSYSLOG_SEVERITY_ERROR,         \
        &SolidSyslogBlockStoreErrorSource,  \
        SOLIDSYSLOG_CAT_STORE_FROZEN,       \
        failedOperation                     \
    )

enum
{
    TEST_BUF_SIZE = SOLIDSYSLOG_MAX_MESSAGE_SIZE,
    SENTINEL = 'Z',
    /* Mirrors the private RECORD_OVERHEAD in SolidSyslogBlockStore.c:
     * MAGIC_SIZE(2) + RECORD_LENGTH_SIZE(2) + SENT_FLAG_SIZE(1). */
    TEST_RECORD_OVERHEAD = 5,
    TEST_RECORDS_PER_BLOCK = 2,
    /* Sized to fit TEST_RECORDS_PER_BLOCK worst-case records - the worst
     * case being max-size data plus max-integrity bytes. Auto-adapts
     * when SOLIDSYSLOG_MAX_MESSAGE_SIZE or the integrity policy bound
     * are tuned. */
    TEST_MAX_BLOCK_SIZE =
        TEST_RECORDS_PER_BLOCK * (SOLIDSYSLOG_MAX_MESSAGE_SIZE + TEST_RECORD_OVERHEAD + SOLIDSYSLOG_MAX_INTEGRITY_SIZE),
    TEST_MAX_BLOCKS = 2
};

static const struct SolidSyslogBlockStoreConfig DEFAULT_CONFIG = {
    nullptr,
    TEST_MAX_BLOCKS,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
};

/* The store's policy function for the fixtures: answers the policy a test
 * configured, read through the context so one function serves every group. */

static enum SolidSyslogDiscardPolicy AnswersNewest(void* context)
{
    (void) context;
    return SOLIDSYSLOG_DISCARD_POLICY_NEWEST;
}

static enum SolidSyslogDiscardPolicy AnswersHalt(void* context)
{
    (void) context;
    return SOLIDSYSLOG_DISCARD_POLICY_HALT;
}

static struct SolidSyslogBlockStoreConfig MakeConfig(struct SolidSyslogBlockDevice* device)
{
    struct SolidSyslogBlockStoreConfig config = DEFAULT_CONFIG;
    config.BlockDevice = device;
    return config;
}

/* Shared fixture - every BlockStore test group needs one FileFake backing the
 * BlockDevice, the BlockDevice itself, and a teardown that closes them in the
 * right order. TEST_BASE / TEST_GROUP_BASE lifts that boilerplate out of every
 * group. Test bodies still reference `file`, `device` directly because they
 * are inherited members. `file` is genuinely a `SolidSyslogFile*` (used for
 * file-layer assertions like `SolidSyslogFile_Exists` and fault injection
 * like `FileFake_FailNextOpen`); the BlockStore concept itself is exercised
 * through `device` and `store`. */
// clang-format off
TEST_BASE(BlockDeviceTestBase)
{
    struct FileFakeStorage storage = {};
    struct SolidSyslogFile* file = nullptr;
    struct SolidSyslogBlockDevice* device = nullptr;

    void setupBlockDeviceFakes()
    {
        file   = FileFake_Create(&storage);
        device = SolidSyslogFileBlockDevice_Create(file, TEST_PATH_PREFIX, TEST_MAX_BLOCK_SIZE);
    }

    /* The store opens its device, and resumes from what is on it, at its first use. */
    static void UseForTheFirstTime(struct SolidSyslogStore* created)
    {
        (void) SolidSyslogStore_HasUnsent(created);
    }

    void teardownBlockDeviceFakes() const
    {
        if (device != nullptr)
        {
            SolidSyslogFileBlockDevice_Destroy(device);
        }
        FileFake_Destroy();
    }

    /* Block size is now a property of the device, not the store config. Tests that
     * exercise a specific block size re-point the fixture device at it (pool size 1,
     * so destroy-then-recreate on the same FileFake, mirroring CreateWithPathPrefix).
     * Idempotent: when the size is unchanged the existing device is reused, so tests
     * that rebuild the store on the same device (e.g. corruption recovery) keep their
     * single persistent file handle. */
    void EnsureDeviceBlockSize(size_t blockSize)
    {
        if (SolidSyslogBlockDevice_GetBlockSize(device) != blockSize)
        {
            SolidSyslogFileBlockDevice_Destroy(device);
            device = SolidSyslogFileBlockDevice_Create(file, TEST_PATH_PREFIX, blockSize);
        }
    }

    /* What a restart does to the device: its open handle goes, and the next
     * operation on a block has to open the file again. */
    void RestartDevice()
    {
        size_t blockSize = SolidSyslogBlockDevice_GetBlockSize(device);
        SolidSyslogFileBlockDevice_Destroy(device);
        device = SolidSyslogFileBlockDevice_Create(file, TEST_PATH_PREFIX, blockSize);
    }
};

// clang-format on

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStore, BlockDeviceTestBase)
{
    struct SolidSyslogStore* store = nullptr;

    void setup() override
    {
        setupBlockDeviceFakes();
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        store = SolidSyslogBlockStore_Create(&config);
    }

    void teardown() override
    {
        SolidSyslogBlockStore_Destroy(store);
        teardownBlockDeviceFakes();
    }
};

// clang-format on

TEST(SolidSyslogBlockStore, CreateReturnsNonNull)
{
    CHECK_TRUE(store != nullptr);
}

TEST(SolidSyslogBlockStore, CreateLeavesTheDeviceAlone)
{
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

TEST(SolidSyslogBlockStore, TheFirstUseOpensTheDevice)
{
    (void) SolidSyslogStore_HasUnsent(store);

    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

TEST(SolidSyslogBlockStore, HasUnsentReturnsFalseOnEmpty)
{
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStore, WriteReturnsTrue)
{
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN));
}

TEST(SolidSyslogBlockStore, WriteOfNoBytesIsRejected)
{
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, TEST_DATA, 0));
}

TEST(SolidSyslogBlockStore, HasUnsentReturnsTrueAfterWrite)
{
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    CHECK_TRUE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStore, ReadNextUnsentReturnsTrueAfterWrite)
{
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
}

TEST(SolidSyslogBlockStore, ReadNextUnsentReturnsWrittenData)
{
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    MEMCMP_EQUAL(TEST_DATA, buf, TEST_DATA_LEN);
}

TEST(SolidSyslogBlockStore, ReadNextUnsentReturnsByteCount)
{
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    LONGS_EQUAL(TEST_DATA_LEN, bytesRead);
}

TEST(SolidSyslogBlockStore, ReadNextUnsentReturnsFalseOnEmpty)
{
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
}

TEST(SolidSyslogBlockStore, ReadNextUnsentSetsZeroBytesOnEmpty)
{
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 99;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    LONGS_EQUAL(0, bytesRead);
}

TEST(SolidSyslogBlockStore, ReadDoesNotWriteBeyondDataLength)
{
    char buf[TEST_BUF_SIZE];
    memset(buf, SENTINEL, sizeof(buf));

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    MEMCMP_EQUAL(TEST_DATA, buf, TEST_DATA_LEN);
    BYTES_EQUAL(SENTINEL, buf[TEST_DATA_LEN]);
}

TEST(SolidSyslogBlockStore, ReadTruncatesWhenBufferTooSmall)
{
    const char* longMessage = "hello world";

    enum
    {
        SMALL_BUF_SIZE = 5
    };

    SolidSyslogStore_Write(store, longMessage, strlen(longMessage));

    char buf[SMALL_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    LONGS_EQUAL(SMALL_BUF_SIZE, bytesRead);
    MEMCMP_EQUAL("hello", buf, SMALL_BUF_SIZE);
}

TEST(SolidSyslogBlockStore, MarkSentThenHasUnsentReturnsFalse)
{
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStore, MarkSentWithoutReadDoesNotCrash)
{
    SolidSyslogStore_MarkSent(store);
}

TEST(SolidSyslogBlockStore, HasUnsentFalseAfterAllSent)
{
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStore, WriteAfterDrainWorks)
{
    SolidSyslogStore_Write(store, "first", strlen("first"));
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    SolidSyslogStore_Write(store, "second", strlen("second"));
    CHECK_TRUE(SolidSyslogStore_HasUnsent(store));
    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    MEMCMP_EQUAL("second", buf, strlen("second"));
}

TEST(SolidSyslogBlockStore, TwoWritesFirstReadReturnsFirst)
{
    SolidSyslogStore_Write(store, "first", strlen("first"));
    SolidSyslogStore_Write(store, "second", strlen("second"));
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    MEMCMP_EQUAL("first", buf, strlen("first"));
}

TEST(SolidSyslogBlockStore, AfterMarkFirstReadReturnsSecond)
{
    SolidSyslogStore_Write(store, "first", strlen("first"));
    SolidSyslogStore_Write(store, "second", strlen("second"));
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    MEMCMP_EQUAL("second", buf, strlen("second"));
    LONGS_EQUAL(strlen("second"), bytesRead);
}

TEST(SolidSyslogBlockStore, FiveWritesDrainAllInOrder)
{
    const char* messages[] = {"msg0", "msg1", "msg2", "msg3", "msg4"};

    enum
    {
        MESSAGE_LEN = 4
    };

    for (const auto* msg : messages)
    {
        SolidSyslogStore_Write(store, msg, MESSAGE_LEN);
    }

    for (const auto* expected : messages)
    {
        char buf[TEST_BUF_SIZE] = {};
        size_t bytesRead = 0U;
        CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
        MEMCMP_EQUAL(expected, buf, MESSAGE_LEN);
        SolidSyslogStore_MarkSent(store);
    }

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStore, TheErrorSourceNamesItsDetailsThroughBlockStoreErrors)
{
    CHECK(SolidSyslogBlockStoreErrors_Name == SolidSyslogBlockStoreErrorSource.DetailName);
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreResume, BlockDeviceTestBase)
{
    struct SolidSyslogStore* store = nullptr;

    void setup() override
    {
        setupBlockDeviceFakes();
    }

    void teardown() override
    {
        SolidSyslogBlockStore_Destroy(store);
        teardownBlockDeviceFakes();
    }

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- total and markedSent have distinct semantics
    void WritePreviousSession(int total, int markedSent)
    {
        RecordPreviousSession(total, markedSent);
        Resume();
    }

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- total and markedSent have distinct semantics
    void RecordPreviousSession(int total, int markedSent)
    {
        Resume();
        WriteMessages(total);
        DrainMessages(markedSent);
        SolidSyslogBlockStore_Destroy(store);
    }

    void Resume()
    {
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        store = SolidSyslogBlockStore_Create(&config);
    }

    void WriteMessages(int count) const
    {
        for (int i = 0; i < count; i++)
        {
            char msg[16];
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg) -- snprintf is the bounded C formatting API
            snprintf(msg, sizeof(msg), "msg%d", i);
            SolidSyslogStore_Write(store, msg, strlen(msg));
        }
    }

    void DrainMessages(int count) const
    {
        char   buf[TEST_BUF_SIZE];
        size_t bytesRead = 0U;
        for (int i = 0; i < count; i++)
        {
            SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
            SolidSyslogStore_MarkSent(store);
        }
    }
};

// clang-format on

TEST(SolidSyslogBlockStoreResume, AWriteBlockWhoseSizeFailsFreezesTheStore)
{
    RecordPreviousSession(3, 1);
    RestartDevice();
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextOpen(file);

    Resume();
    UseForTheFirstTime(store);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_SIZE_FAILED);
}

TEST(SolidSyslogBlockStoreResume, HasUnsentAfterResume)
{
    WritePreviousSession(3, 1);
    CHECK_TRUE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreResume, ReadReturnsFirstUnsent)
{
    WritePreviousSession(3, 1);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    MEMCMP_EQUAL("msg1", buf, strlen("msg1"));
}

TEST(SolidSyslogBlockStoreResume, DrainsRemainingUnsent)
{
    WritePreviousSession(3, 1);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    MEMCMP_EQUAL("msg1", buf, strlen("msg1"));
    SolidSyslogStore_MarkSent(store);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    MEMCMP_EQUAL("msg2", buf, strlen("msg2"));
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreResume, AllSentReturnsNoUnsent)
{
    WritePreviousSession(3, 3);
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreResume, EmptyPreviousSessionReturnsNoUnsent)
{
    WritePreviousSession(0, 0);
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreResume, CanWriteNewMessagesAfterResume)
{
    WritePreviousSession(2, 1);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    SolidSyslogStore_Write(store, "new", strlen("new"));
    CHECK_TRUE(SolidSyslogStore_HasUnsent(store));
    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    MEMCMP_EQUAL("new", buf, strlen("new"));
}

TEST(SolidSyslogBlockStoreResume, AWriteBlockWhoseFileSizeFailsFreezesTheStore)
{
    RecordPreviousSession(3, 1);
    RestartDevice();
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextSize(file);

    Resume();
    UseForTheFirstTime(store);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_SIZE_FAILED);
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreDestroy, BlockDeviceTestBase)
{
    void setup() override
    {
        setupBlockDeviceFakes();
    }

    void teardown() override
    {
        teardownBlockDeviceFakes();
    }
};

// clang-format on

TEST(SolidSyslogBlockStoreDestroy, DoubleDestroyDoesNotCrash)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    struct SolidSyslogStore* store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogBlockStore_Destroy(store);
    SolidSyslogBlockStore_Destroy(store);
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreConfig, BlockDeviceTestBase)
{
    struct SolidSyslogStore*   store   = nullptr;
    struct SolidSyslogSecurityPolicy policy = {};

    void setup() override
    {
        setupBlockDeviceFakes();
    }

    void teardown() override
    {
        SolidSyslog_SetErrorHandler(nullptr, nullptr);
        SolidSyslogBlockStore_Destroy(store);
        teardownBlockDeviceFakes();
    }

    void CreateWithMaxBlocks(size_t maxBlocks)
    {
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        config.MaxBlocks = maxBlocks;
        store = SolidSyslogBlockStore_Create(&config);
    }

    void CreateOnADeviceOf(size_t blockCount)
    {
        /* One worst-case record to a block, which the fake holds whatever the tunables are. */
        struct SolidSyslogBlockDevice* sized = BlockDeviceFake_Create(
            SOLIDSYSLOG_MAX_MESSAGE_SIZE + TEST_RECORD_OVERHEAD + SOLIDSYSLOG_MAX_INTEGRITY_SIZE
        );
        BlockDeviceFake_SetBlockCount(blockCount);
        struct SolidSyslogBlockStoreConfig config = MakeConfig(sized);
        store = SolidSyslogBlockStore_Create(&config);
    }

    void CreateWithMaxBlockSize(size_t maxBlockSize)
    {
        EnsureDeviceBlockSize(maxBlockSize);
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        store = SolidSyslogBlockStore_Create(&config);
    }

    void CreateWithPathPrefix(const char* prefix)
    {
        SolidSyslogFileBlockDevice_Destroy(device);
        device = SolidSyslogFileBlockDevice_Create(file, prefix, 4096);
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        store = SolidSyslogBlockStore_Create(&config);
    }

    /* TrailerSize is a uint16_t, so at a reservation of UINT16_MAX or more no
     * policy can exceed it. A size it cannot hold exits the test rather than
     * wrapping, and the test exits rather than being compiled out. */
    void CreateWithTrailerSize(size_t trailerSize)
    {
        if (trailerSize > UINT16_MAX)
        {
            UT_PRINT("Trailer size > UINT16_MAX - no policy can declare it");
            TEST_EXIT;
        }
        policy.TrailerSize = static_cast<uint16_t>(trailerSize);
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        config.SecurityPolicy = &policy;
        store = SolidSyslogBlockStore_Create(&config);
    }

    void VerifyWriteAndReadBack() const
    {
        LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN));
        char   buf[TEST_BUF_SIZE] = {};
        size_t bytesRead = 0U;
        SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
        MEMCMP_EQUAL(TEST_DATA, buf, TEST_DATA_LEN);
    }
};

// clang-format on

TEST(SolidSyslogBlockStoreConfig, MaxBlocksZeroClampedToMinimum)
{
    CreateWithMaxBlocks(0);
    VerifyWriteAndReadBack();
}

TEST(SolidSyslogBlockStoreConfig, MaxBlocksOneClampedToMinimum)
{
    CreateWithMaxBlocks(1);
    VerifyWriteAndReadBack();
}

TEST(SolidSyslogBlockStoreConfig, MaxBlocksHundredClampedToMaximum)
{
    CreateWithMaxBlocks(100);
    VerifyWriteAndReadBack();
}

TEST(SolidSyslogBlockStoreConfig, ZeroBlockSizeUsesDeviceDefault)
{
    CreateWithMaxBlockSize(0);
    VerifyWriteAndReadBack();
}

TEST(SolidSyslogBlockStoreConfig, BelowMinimumBlockSizeIsGrownAndStoreWorks)
{
    CreateWithMaxBlockSize(1);
    CHECK(store != SolidSyslogNullStore_Get());
    VerifyWriteAndReadBack();
}

TEST(SolidSyslogBlockStoreConfig, BelowMinimumBlockSizeReportsWarning)
{
    ErrorHandlerFake_Install(nullptr);
    CreateWithMaxBlockSize(1);
    CHECK_ERROR_EVENT(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_BLOCK_TOO_SMALL
    );
}

TEST(SolidSyslogBlockStoreConfig, FilenameExactlyAtMaxPath)
{
    /* SOLIDSYSLOG_MAX_PATH_SIZE=128, suffix "00.log"=6, null=1, so max prefix=121 chars */
    char prefix[122];
    memset(prefix, 'A', 121);
    prefix[121] = '\0';

    CreateWithPathPrefix(prefix);
    UseForTheFirstTime(store);

    char expected[129];
    memset(expected, 'A', 121);
    memcpy(expected + 121, "00.log", 7);

    CHECK_TRUE(SolidSyslogFile_Exists(file, expected));
}

TEST(SolidSyslogBlockStoreConfig, FilenameTruncatedWhenPrefixTooLong)
{
    /* SOLIDSYSLOG_MAX_PATH_SIZE=128. A 127-char prefix leaves 1 byte for digits and
       suffix. FormatFilename must not write past the buffer - prior to
       the fix, SolidSyslogFormat_Character wrote 2 bytes unconditionally
       (char + null), overflowing filename[128]. ASan detects this. */
    char prefix[128];
    memset(prefix, 'B', 127);
    prefix[127] = '\0';

    CreateWithPathPrefix(prefix);
    VerifyWriteAndReadBack();
}

TEST(SolidSyslogBlockStoreConfig, NullSecurityPolicyDefaultsToNoOp)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.SecurityPolicy = nullptr;
    store = SolidSyslogBlockStore_Create(&config);
    VerifyWriteAndReadBack();
}

TEST(SolidSyslogBlockStoreConfig, APolicyWhoseTrailerFillsTheReservationIsAccepted)
{
    CreateWithTrailerSize(SOLIDSYSLOG_MAX_INTEGRITY_SIZE);
    CHECK(store != SolidSyslogNullStore_Get());
}

TEST(SolidSyslogBlockStoreConfig, APolicyWhoseTrailerDoesNotFitIsRefused)
{
    CreateWithTrailerSize(SOLIDSYSLOG_MAX_INTEGRITY_SIZE + 1U);
    POINTERS_EQUAL(SolidSyslogNullStore_Get(), store);
}

TEST(SolidSyslogBlockStoreConfig, APolicyWhoseTrailerDoesNotFitIsReportedAsFatal)
{
    ErrorHandlerFake_Install(nullptr);
    CreateWithTrailerSize(SOLIDSYSLOG_MAX_INTEGRITY_SIZE + 1U);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_TRAILER_TOO_LARGE
    );
}

TEST(SolidSyslogBlockStoreConfig, ANullConfigIsRefused)
{
    store = SolidSyslogBlockStore_Create(nullptr);
    POINTERS_EQUAL(SolidSyslogNullStore_Get(), store);
}

TEST(SolidSyslogBlockStoreConfig, ANullConfigIsReportedAsFatal)
{
    ErrorHandlerFake_Install(nullptr);
    store = SolidSyslogBlockStore_Create(nullptr);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_NULL_CONFIG
    );
}

TEST(SolidSyslogBlockStoreConfig, ANullBlockDeviceIsRefused)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(nullptr);
    store = SolidSyslogBlockStore_Create(&config);
    POINTERS_EQUAL(SolidSyslogNullStore_Get(), store);
}

TEST(SolidSyslogBlockStoreConfig, ANullBlockDeviceIsReportedAsFatal)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogBlockStoreConfig config = MakeConfig(nullptr);
    store = SolidSyslogBlockStore_Create(&config);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_NULL_BLOCK_DEVICE
    );
}

TEST(SolidSyslogBlockStoreConfig, ADeviceOfThreeBlocksIsRefused)
{
    CreateOnADeviceOf(3);
    POINTERS_EQUAL(SolidSyslogNullStore_Get(), store);
}

TEST(SolidSyslogBlockStoreConfig, ADeviceOfThreeBlocksIsReportedAsFatal)
{
    ErrorHandlerFake_Install(nullptr);
    CreateOnADeviceOf(3);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_TOO_FEW_BLOCKS
    );
}

/* The Null block device is a store that is not wanted, as the Null store is to
 * the logger. */
TEST(SolidSyslogBlockStoreConfig, TheNullBlockDeviceGetsTheNullStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(SolidSyslogNullBlockDevice_Get());
    store = SolidSyslogBlockStore_Create(&config);
    POINTERS_EQUAL(SolidSyslogNullStore_Get(), store);
}

TEST(SolidSyslogBlockStoreConfig, TheNullBlockDeviceIsNotReported)
{
    ErrorHandlerFake_Install(nullptr);
    struct SolidSyslogBlockStoreConfig config = MakeConfig(SolidSyslogNullBlockDevice_Get());
    store = SolidSyslogBlockStore_Create(&config);
    LONGS_EQUAL(0, ErrorHandlerFake_HandleCallCount());
}

TEST(SolidSyslogBlockStoreConfig, TheNullBlockDeviceIsNotReportedForAPolicyItWillNeverUse)
{
    ErrorHandlerFake_Install(nullptr);
    policy.TrailerSize = static_cast<uint16_t>(SOLIDSYSLOG_MAX_INTEGRITY_SIZE + 1U);
    struct SolidSyslogBlockStoreConfig config = MakeConfig(SolidSyslogNullBlockDevice_Get());
    config.SecurityPolicy = &policy;
    store = SolidSyslogBlockStore_Create(&config);
    LONGS_EQUAL(0, ErrorHandlerFake_HandleCallCount());
}

/* Only the Null block device says no store is wanted. Another device that
 * answers no blocks is one that has gone wrong. */
TEST(SolidSyslogBlockStoreConfig, ADeviceOtherThanTheNullOneThatAnswersNoBlocksIsReported)
{
    ErrorHandlerFake_Install(nullptr);
    CreateOnADeviceOf(0);
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_BAD_CONFIG,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_TOO_FEW_BLOCKS
    );
}

TEST(SolidSyslogBlockStoreConfig, ADeviceOfFourBlocksIsAccepted)
{
    CreateOnADeviceOf(4);
    CHECK(store != SolidSyslogNullStore_Get());
}

TEST(SolidSyslogBlockStoreConfig, AStoreOnADeviceOfFourBlocksKeepsWritingPastItsLastBlock)
{
    CreateOnADeviceOf(4);
    char maxMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};

    for (int record = 0; record < 40; record++)
    {
        LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
    }
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreErrors, BlockDeviceTestBase)
{
    struct SolidSyslogStore*   store   = nullptr;

    void setup() override
    {
        setupBlockDeviceFakes();
    }

    void teardown() override
    {
        SolidSyslogBlockStore_Destroy(store);
        teardownBlockDeviceFakes();
    }
};

// clang-format on

TEST(SolidSyslogBlockStoreErrors, AStoreThatFailedToOpenKeepsNothing)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    FileFake_FailNextOpen(file);
    store = SolidSyslogBlockStore_Create(&config);

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN));
    CHECK_TRUE(SolidSyslogStore_IsTransient(store));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

TEST(SolidSyslogBlockStoreErrors, WriteReturnsFalseOnWriteFailure)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    FileFake_FailNextWrite(file);
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN));
}

TEST(SolidSyslogBlockStoreErrors, ReadReturnsFalseOnReadFailure)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    FileFake_FailNextRead(file);

    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    LONGS_EQUAL(0, bytesRead);
}

TEST(SolidSyslogBlockStoreErrors, AReadFailureFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextRead(file);

    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_READ_FAILED);
}

TEST(SolidSyslogBlockStoreErrors, AFailedReadOfARecordBodyFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    FileFake_FailReadAfter(file, 1); /* the header reads, the body does not */

    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CHECK_TRUE(SolidSyslogStore_IsTransient(store));
}

TEST(SolidSyslogBlockStoreErrors, AReadFailureWhileResumingFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    SolidSyslogBlockStore_Destroy(store);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextRead(file);

    store = SolidSyslogBlockStore_Create(&config);
    UseForTheFirstTime(store);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_READ_FAILED);
}

TEST(SolidSyslogBlockStoreErrors, ASentFlagThatWillNotReadWhileResumingFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    SolidSyslogBlockStore_Destroy(store);
    FileFake_FailReadAfter(file, 1); /* the header reads; the sent flag does not */

    store = SolidSyslogBlockStore_Create(&config);
    UseForTheFirstTime(store);

    CHECK_TRUE(SolidSyslogStore_IsTransient(store));
}

TEST(SolidSyslogBlockStoreErrors, AWriteBlockThatWillNotReadToItsEndWhileResumingFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);
    SolidSyslogBlockStore_Destroy(store);
    ErrorHandlerFake_Install(nullptr);
    /* The scan reads two headers and two flags to find the unsent record; the
     * walk from there to the end of the block does not get its header. */
    FileFake_FailReadAfter(file, 4);

    store = SolidSyslogBlockStore_Create(&config);
    UseForTheFirstTime(store);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_READ_FAILED);
}

TEST(SolidSyslogBlockStoreErrors, MarkSentFailureFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextWrite(file);

    SolidSyslogStore_MarkSent(store);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_MARK_SENT_FAILED);
}

TEST(SolidSyslogBlockStoreErrors, ARecordWhoseSentFlagWouldNotWriteIsNotReadAgain)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    FileFake_FailNextWrite(file);

    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
}

TEST(SolidSyslogBlockStoreErrors, CreateDoesNotAskADeviceThatWillNotOpen)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextOpen(file);

    store = SolidSyslogBlockStore_Create(&config);

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogBlockStoreErrors, TheQueriesAndAMarkLeaveTheDeviceUnopened)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextOpen(file);
    store = SolidSyslogBlockStore_Create(&config);

    (void) SolidSyslogStore_GetUsedBytes(store);
    (void) SolidSyslogStore_GetTotalBytes(store);
    (void) SolidSyslogStore_IsTransient(store);
    SolidSyslogStore_MarkSent(store);

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogBlockStoreErrors, AFirstUseThatIsAReadResumesFromTheDevice)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    SolidSyslogBlockStore_Destroy(store);
    store = SolidSyslogBlockStore_Create(&config);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;

    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));

    LONGS_EQUAL(TEST_DATA_LEN, bytesRead);
}

TEST(SolidSyslogBlockStoreErrors, AFirstUseThatIsAWriteAppendsAfterWhatIsOnTheDevice)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    size_t usedByOneRecord = SolidSyslogStore_GetUsedBytes(store);
    SolidSyslogBlockStore_Destroy(store);
    store = SolidSyslogBlockStore_Create(&config);

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN));

    LONGS_EQUAL(2U * usedByOneRecord, SolidSyslogStore_GetUsedBytes(store));
}

TEST(SolidSyslogBlockStoreErrors, UsedBytesAreZeroUntilTheStoreHasOpened)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    SolidSyslogBlockStore_Destroy(store);

    store = SolidSyslogBlockStore_Create(&config);

    LONGS_EQUAL(0, SolidSyslogStore_GetUsedBytes(store));
    UseForTheFirstTime(store);
    CHECK_TRUE(SolidSyslogStore_GetUsedBytes(store) > 0U);
}

TEST(SolidSyslogBlockStoreErrors, OpenFailureFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextOpen(file);

    store = SolidSyslogBlockStore_Create(&config);
    UseForTheFirstTime(store);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_OPEN_FAILED);
}

TEST(SolidSyslogBlockStoreErrors, AFileSizeFailureUnderAppendFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextSize(file);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_APPEND_FAILED);
}

TEST(SolidSyslogBlockStoreErrors, AppendFailureFreezesTheStore)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextWrite(file);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_APPEND_FAILED);
}

TEST(SolidSyslogBlockStoreErrors, AFrozenStoreIsTransient)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    FileFake_FailNextWrite(file);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CHECK_TRUE(SolidSyslogStore_IsTransient(store));
}

TEST(SolidSyslogBlockStoreErrors, AFrozenStoreHasNothingUnsent)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    FileFake_FailNextWrite(file);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreErrors, AFrozenStoreNoLongerWritesToTheDevice)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    FileFake_FailNextWrite(file);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    size_t sizeWhenFrozen = FileFake_FileSize();

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN));
    LONGS_EQUAL(sizeWhenFrozen, FileFake_FileSize());
}

TEST(SolidSyslogBlockStoreErrors, AFrozenStoreReportsOnlyOnce)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextWrite(file);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    FileFake_FailNextWrite(file);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogBlockStoreErrors, ACreateAndWriteThatSucceedReportNothing)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    ErrorHandlerFake_Install(nullptr);

    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreRotation, BlockDeviceTestBase)
{
    static const size_t RECORD_OVERHEAD    = 5; /* 2 (magic) + 2 (length) + 1 (sent flag) */
    static const size_t ONE_MAX_MSG_RECORD = SOLIDSYSLOG_MAX_MESSAGE_SIZE + RECORD_OVERHEAD;

    struct SolidSyslogStore* store = nullptr;
    char maxMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    enum SolidSyslogDiscardPolicy configuredPolicy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST;

    void setup() override
    {
        setupBlockDeviceFakes();
        memset(maxMsg, 'A', sizeof(maxMsg));
    }

    void teardown() override
    {
        SolidSyslogBlockStore_Destroy(store);
        teardownBlockDeviceFakes();
    }

    void CreateWithMaxBlockSize(size_t maxBlockSize, enum SolidSyslogDiscardPolicy policy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST,
                               size_t maxBlocks = 2)
    {
        EnsureDeviceBlockSize(maxBlockSize);
        struct SolidSyslogBlockStoreConfig config = DEFAULT_CONFIG;
        config.BlockDevice       = device;
        config.MaxBlocks          = maxBlocks;
        configuredPolicy         = policy;
        config.GetDiscardPolicy  = AnswersConfiguredPolicy;
        config.DiscardPolicyContext = &configuredPolicy;
        store = SolidSyslogBlockStore_Create(&config);
    }

    void WriteMaxMsg()
    {
        SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg));
    }

    /* Blocks 00 to 02 under a ceiling of two: what a restart finds after a
     * power cut between a rotation's take and its eviction. */
    void ResumeThreeBlocksUnderACeilingOfTwo(enum SolidSyslogDiscardPolicy policy)
    {
        CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_OLDEST, 3);
        WriteMaxMsg();
        WriteMaxMsg();
        WriteMaxMsg();
        SolidSyslogBlockStore_Destroy(store);
        RestartDevice();
        CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, policy, 2);
        UseForTheFirstTime(store);
    }
};

// clang-format on

TEST(SolidSyslogBlockStoreRotation, WriteRotatesToNewBlockWhenFull)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg();
    WriteMaxMsg();
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
}

TEST(SolidSyslogBlockStoreRotation, WriteDoesNotRotateWhenBlockHasSpace)
{
    CreateWithMaxBlockSize(2 * ONE_MAX_MSG_RECORD);
    WriteMaxMsg();
    WriteMaxMsg();
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
}

TEST(SolidSyslogBlockStoreRotation, HasUnsentReturnsTrueAfterRotation)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg();
    WriteMaxMsg();
    CHECK_TRUE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreRotation, ReadReturnsFirstBlockAfterRotation)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char firstMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(firstMsg, 'B', sizeof(firstMsg));
    SolidSyslogStore_Write(store, firstMsg, sizeof(firstMsg));

    WriteMaxMsg(); /* rotates to block 01 */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    LONGS_EQUAL(sizeof(firstMsg), bytesRead);
    BYTES_EQUAL('B', buf[0]);
}

TEST(SolidSyslogBlockStoreRotation, MarkSentAdvancesReadToSecondBlock)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char firstMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(firstMsg, 'B', sizeof(firstMsg));
    SolidSyslogStore_Write(store, firstMsg, sizeof(firstMsg));

    WriteMaxMsg(); /* rotates to block 01 */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    LONGS_EQUAL(SOLIDSYSLOG_MAX_MESSAGE_SIZE, bytesRead);
    BYTES_EQUAL('A', buf[0]);
}

TEST(SolidSyslogBlockStoreRotation, FullDrainAcrossTwoBlocksHasUnsentFalse)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg();
    WriteMaxMsg();

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreRotation, DiscardOldestDeletesOldestBlockWhenAtMaxBlocks)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 - now at maxBlocks=2 */
    WriteMaxMsg(); /* block 02 - must discard 00 */

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store02.log"));
}

TEST(SolidSyslogBlockStoreRotation, EvictingABlockOfUnsentRecordsReportsTheRecordsLost)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 - now at maxBlocks=2 */
    ErrorHandlerFake_Install(nullptr);

    WriteMaxMsg(); /* block 02 - evicts 00 */

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_RECORDS_LOST,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_BLOCK_EVICTED
    );
}

TEST(SolidSyslogBlockStoreRotation, ARunOfEvictionsOfUnsentRecordsIsReportedOnce)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 - now at maxBlocks=2 */
    ErrorHandlerFake_Install(nullptr);

    WriteMaxMsg(); /* block 02 - evicts 00 */
    WriteMaxMsg(); /* block 03 - evicts 01 */

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogBlockStoreRotation, ABlockLeftFullySentByAnEarlierRunIsDisposedRatherThanReportedAsEvicted)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 - now at maxBlocks=2 */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    FileFake_FailNextDelete(file);
    SolidSyslogStore_MarkSent(store); /* block 00 sent, but left on the device */
    SolidSyslogBlockStore_Destroy(store);
    RestartDevice();
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    ErrorHandlerFake_Install(nullptr);

    WriteMaxMsg(); /* block 02 */

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogBlockStoreRotation, ARotationThatEvictsNothingUnsentEndsTheRunSoTheNextEvictionIsReportedAgain)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 - now at maxBlocks=2 */
    ErrorHandlerFake_Install(nullptr);
    WriteMaxMsg(); /* block 02 - evicts 00 */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store); /* block 01 drained and disposed */
    WriteMaxMsg(); /* block 03 - evicts nothing */

    WriteMaxMsg(); /* block 04 - evicts 02 */

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogBlockStoreRotation, DiscardOldestSurvivingDataIsReadable)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char firstMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(firstMsg, 'B', sizeof(firstMsg));
    SolidSyslogStore_Write(store, firstMsg, sizeof(firstMsg)); /* block 00 */

    char secondMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(secondMsg, 'C', sizeof(secondMsg));
    SolidSyslogStore_Write(store, secondMsg, sizeof(secondMsg)); /* block 01 */

    WriteMaxMsg(); /* block 02 - discards 00 */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    LONGS_EQUAL(SOLIDSYSLOG_MAX_MESSAGE_SIZE, bytesRead);
    BYTES_EQUAL('C', buf[0]);
}

TEST(SolidSyslogBlockStoreRotation, DiscardOldestDrainYieldsOnlySurvivingRecords)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char firstMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(firstMsg, 'B', sizeof(firstMsg));
    SolidSyslogStore_Write(store, firstMsg, sizeof(firstMsg)); /* block 00 - will be discarded */

    char secondMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(secondMsg, 'C', sizeof(secondMsg));
    SolidSyslogStore_Write(store, secondMsg, sizeof(secondMsg)); /* block 01 - survives */

    WriteMaxMsg(); /* block 02 - triggers discard of block 00 */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;

    /* First record should be from surviving block 01, not discarded block 00 */
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    BYTES_EQUAL('C', buf[0]);
    SolidSyslogStore_MarkSent(store);

    /* Second record from block 02 */
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    BYTES_EQUAL('A', buf[0]);
    SolidSyslogStore_MarkSent(store);

    /* No more records */
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreRotation, DiscardNewestReturnsFalseWhenAtMaxBlocks)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 - now at maxBlocks=2 */

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
}

/* The policy is the integrator's function, asked when the store has to decide. */
TEST(SolidSyslogBlockStoreRotation, AStoreWhosePolicyFunctionAnswersNewestRefusesTheRecordThatDoesNotFit)
{
    EnsureDeviceBlockSize(ONE_MAX_MSG_RECORD);
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.GetDiscardPolicy = AnswersNewest;
    store = SolidSyslogBlockStore_Create(&config);

    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 - now at maxBlocks=2 */

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
}

/* The function is asked each time, so an answer that changes on a running
 * device takes effect at the next write that does not fit. */
TEST(SolidSyslogBlockStoreRotation, AStoreWhosePolicyFunctionChangesItsAnswerAppliesTheNewAnswer)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 - now at maxBlocks=2 */
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));

    configuredPolicy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST;

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
}

TEST(SolidSyslogBlockStoreRotation, ARunResumedOverItsCeilingIsEvictedDownToItAndTheEvictionReported)
{
    ResumeThreeBlocksUnderACeilingOfTwo(SOLIDSYSLOG_DISCARD_POLICY_OLDEST);
    ErrorHandlerFake_Install(nullptr);

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg))); /* block 03 */

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store02.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store03.log"));
    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_RECORDS_LOST,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_BLOCK_EVICTED
    );
}

/* Newest keeps what is stored, over the ceiling or not; the policy answering
 * Oldest later brings the run down at the next write that needs a block. */
TEST(SolidSyslogBlockStoreRotation, ARunResumedOverItsCeilingUnderNewestIsKeptUntilThePolicyAnswersOldest)
{
    ResumeThreeBlocksUnderACeilingOfTwo(SOLIDSYSLOG_DISCARD_POLICY_NEWEST);

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store03.log"));

    configuredPolicy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST;

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg))); /* block 03 */
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
}

/* The write's two reports, in the order things happened: the records the
 * eviction lost, then the freeze. */
#define CHECK_EVICTION_REPORTED_AHEAD_OF_THE_FREEZE()                                           \
    {                                                                                           \
        CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);                                            \
        LONGS_EQUAL(SOLIDSYSLOG_CAT_STORE_RECORDS_LOST, ErrorHandlerFake_CategoryAt(0));        \
        LONGS_EQUAL(SOLIDSYSLOG_BLOCK_STORE_ERROR_BLOCK_EVICTED, ErrorHandlerFake_DetailAt(0)); \
        LONGS_EQUAL(SOLIDSYSLOG_CAT_STORE_FROZEN, ErrorHandlerFake_CategoryAt(1));              \
    }

TEST(SolidSyslogBlockStoreRotation, AnEvictionBeforeATakeThatFailsIsReportedAheadOfTheFreeze)
{
    ResumeThreeBlocksUnderACeilingOfTwo(SOLIDSYSLOG_DISCARD_POLICY_OLDEST);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextOpen(file);

    WriteMaxMsg(); /* evicts block 00, then taking block 03 fails */

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_EVICTION_REPORTED_AHEAD_OF_THE_FREEZE();
}

TEST(SolidSyslogBlockStoreRotation, AnEvictionBeforeATakeIsReportedAheadOfAFreezeAfterTheAppend)
{
    ResumeThreeBlocksUnderACeilingOfTwo(SOLIDSYSLOG_DISCARD_POLICY_OLDEST);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailDeleteAfter(file, 1);

    WriteMaxMsg(); /* evicts block 00, takes block 03, then evicting block 01 fails */

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store03.log"));
    CHECK_EVICTION_REPORTED_AHEAD_OF_THE_FREEZE();
}

TEST(SolidSyslogBlockStoreRotation, ResumeHasUnsentWhenMultipleBlocksExist)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    SolidSyslogBlockStore_Destroy(store);

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    CHECK_TRUE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreRotation, ResumeDrainsAcrossBlocksInOrder)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char firstMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(firstMsg, 'B', sizeof(firstMsg));
    SolidSyslogStore_Write(store, firstMsg, sizeof(firstMsg)); /* block 00 */

    WriteMaxMsg(); /* block 01 - 'A' */
    SolidSyslogBlockStore_Destroy(store);

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    BYTES_EQUAL('B', buf[0]);
    SolidSyslogStore_MarkSent(store);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    BYTES_EQUAL('A', buf[0]);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreRotation, ResumeContinuesWritingToCorrectBlock)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    SolidSyslogBlockStore_Destroy(store);

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* should rotate to block 01, not overwrite 00 */

    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
}

TEST(SolidSyslogBlockStoreRotation, ResumeWithMultipleBlocksCanWriteNewMessage)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    SolidSyslogBlockStore_Destroy(store);

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char newMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(newMsg, 'N', sizeof(newMsg));
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, newMsg, sizeof(newMsg)));

    /* Should have rotated to block 02 - block 01 was full */
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store02.log"));
}

TEST(SolidSyslogBlockStoreRotation, ResumeWriteAppendsToPartiallyFilledWriteBlock)
{
    static const size_t TWO_MAX_MSG_RECORDS = 2 * ONE_MAX_MSG_RECORD;

    CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS);
    WriteMaxMsg(); /* block 00, record 1 */
    WriteMaxMsg(); /* block 00, record 2 - block 00 full */
    WriteMaxMsg(); /* block 01, record 1 - block 01 partially filled */
    SolidSyslogBlockStore_Destroy(store);

    CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS);

    /* Write should append to block 01, not rotate */
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store02.log"));
}

/* Regression: when the read block is closed/full and the write block is
 * partially filled, the resume scan must bound by the read block's actual
 * size, not by WritePosition (which is the size of the write block). Prior
 * to the fix the scan stopped at WritePosition and a sent record in the
 * read block could be re-emitted on resume. */
TEST(SolidSyslogBlockStoreRotation, ResumeFindsUnsentInClosedReadBlockWhenWriteBlockPartial)
{
    /* Three max-msg records per block so the read block holds multiple sent
     * records past WritePosition (== size of the partially-filled write block). */
    static const size_t THREE_MAX_MSG_RECORDS = 3 * ONE_MAX_MSG_RECORD;

    CreateWithMaxBlockSize(THREE_MAX_MSG_RECORDS, SOLIDSYSLOG_DISCARD_POLICY_OLDEST, /* maxBlocks */ 3);

    char msg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    for (char i = 0; i < 4; i++)
    {
        memset(msg, 'A' + i, sizeof(msg));
        SolidSyslogStore_Write(store, msg, sizeof(msg));
    }
    /* records 0..2 fill block 0; record 3 lands in block 1 (partially full) */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    for (int i = 0; i < 2; i++)
    {
        SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
        SolidSyslogStore_MarkSent(store);
    }
    /* records 0, 1 in block 0 marked sent; record 2 still unsent */

    SolidSyslogBlockStore_Destroy(store);
    CreateWithMaxBlockSize(THREE_MAX_MSG_RECORDS, SOLIDSYSLOG_DISCARD_POLICY_OLDEST, 3);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    BYTES_EQUAL('A' + 2, buf[0]); /* record 2, not a re-emit of record 1 */
}

TEST(SolidSyslogBlockStoreRotation, SequenceWrapsFrom99To00)
{
    /* Pre-seed block 99 on disk so the scan finds it as the write block */
    SolidSyslogFile_Open(file, "/tmp/test_store99.log");
    SolidSyslogFile_Close(file);

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* fills block 99 */
    WriteMaxMsg(); /* should wrap to block 00 */

    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

TEST(SolidSyslogBlockStoreRotation, WriteAfterDrainRotatesToNextBlock)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg();

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));

    /* Drained block still occupies space - next write rotates */
    WriteMaxMsg();
    CHECK_TRUE(SolidSyslogStore_HasUnsent(store));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
}

TEST(SolidSyslogBlockStoreRotation, MixedMessageSizesDrainCorrectlyAcrossBlocks)
{
    static const size_t SHORT_LEN = 7;

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char shortMsg[SHORT_LEN];
    memset(shortMsg, 'S', SHORT_LEN);
    SolidSyslogStore_Write(store, shortMsg, SHORT_LEN); /* block 00 - small record */

    WriteMaxMsg(); /* block 01 - max record */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    LONGS_EQUAL(SHORT_LEN, bytesRead);
    BYTES_EQUAL('S', buf[0]);
    SolidSyslogStore_MarkSent(store);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    LONGS_EQUAL(SOLIDSYSLOG_MAX_MESSAGE_SIZE, bytesRead);
    BYTES_EQUAL('A', buf[0]);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreRotation, ContinuousDiscardWithoutReadingSurvivorsCorrect)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    /* Write 5 messages across 5 blocks - maxBlocks=2 means 3 are discarded */
    char msgs[5][SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-constant-array-index) -- loop index is bounded by literal 5
    for (int i = 0; i < 5; i++)
    {
        memset(msgs[i], 'A' + i, sizeof(msgs[i]));
        SolidSyslogStore_Write(store, msgs[i], sizeof(msgs[i]));
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-constant-array-index)

    /* Only blocks 03 and 04 should survive */
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store02.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store03.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store04.log"));

    /* Drain - should get msg3 ('D') then msg4 ('E') */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    BYTES_EQUAL('D', buf[0]);
    SolidSyslogStore_MarkSent(store);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    BYTES_EQUAL('E', buf[0]);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreRotation, MaxBlocksAtUpperLimit)
{
    enum
    {
        MAX_BLOCKS = 98
    };

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_OLDEST, MAX_BLOCKS);

    /* Fill all 98 blocks */
    for (int i = 0; i < MAX_BLOCKS; i++)
    {
        WriteMaxMsg();
    }

    /* All 98 blocks should exist (00-97) */
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store97.log"));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store98.log"));

    /* One more write - should discard block 00 and create block 98 */
    WriteMaxMsg();

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store98.log"));
}

TEST(SolidSyslogBlockStoreRotation, MultipleRecordsPerBlockDrainAcrossRotation)
{
    static const size_t TWO_MAX_MSG_RECORDS = 2 * ONE_MAX_MSG_RECORD;

    CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS);

    char msg0[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(msg0, 'X', sizeof(msg0));
    SolidSyslogStore_Write(store, msg0, sizeof(msg0)); /* block 00, record 1 */

    char msg1[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(msg1, 'Y', sizeof(msg1));
    SolidSyslogStore_Write(store, msg1, sizeof(msg1)); /* block 00, record 2 */

    WriteMaxMsg(); /* block 01, record 1 - 'A' */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    BYTES_EQUAL('X', buf[0]);
    SolidSyslogStore_MarkSent(store);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    BYTES_EQUAL('Y', buf[0]);
    SolidSyslogStore_MarkSent(store);

    memset(buf, 0, sizeof(buf));
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    BYTES_EQUAL('A', buf[0]);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreRotation, MarkSentDisposesOlderBlockWhenDrained)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* rotates to block 01 */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

TEST(SolidSyslogBlockStoreRotation, MarkSentDoesNotDisposeActiveWriteBlock)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 - also the active write block */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

TEST(SolidSyslogBlockStoreRotation, RotationDisposesPriorBlockWhenAlreadyDrained)
{
    /* Interleaved drain pattern: MarkSent fires for the only record in block 00
     * while it is still the active write block, so dispose-on-empty cannot fire
     * yet. The trigger must re-evaluate after the next Write rotates writeSequence
     * to 01 - otherwise the just-filled-and-drained block lingers until capacity
     * pressure forces discard. This pattern is what the threaded service thread
     * does in practice. */
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    WriteMaxMsg();
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));

    WriteMaxMsg(); /* triggers rotation; block 00 becomes non-active */

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

TEST(SolidSyslogBlockStoreRotation, WriteReturnsFalseWhenRotationAcquireFails)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* fills block 00 */

    FileFake_FailNextOpen(file); /* next Acquire on rotation will fail */
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
}

TEST(SolidSyslogBlockStoreRotation, RotationAcquireFailureFreezesTheStore)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* fills block 00 */
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextOpen(file);

    WriteMaxMsg();

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_ROTATE_FAILED);
}

TEST(SolidSyslogBlockStoreRotation, AFullStoreDiscardingTheNewestReportsTheRecordLost)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    WriteMaxMsg();
    WriteMaxMsg(); /* both blocks full */
    ErrorHandlerFake_Install(nullptr);

    WriteMaxMsg();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_RECORDS_LOST,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_RECORD_REFUSED
    );
}

TEST(SolidSyslogBlockStoreRotation, AFullStoreThatHaltsReportsTheRecordLost)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_HALT);
    WriteMaxMsg();
    WriteMaxMsg(); /* both blocks full */
    ErrorHandlerFake_Install(nullptr);

    WriteMaxMsg();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_RECORDS_LOST,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_RECORD_REFUSED
    );
}

TEST(SolidSyslogBlockStoreRotation, ARunOfRefusedRecordsIsReportedOnce)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    WriteMaxMsg();
    WriteMaxMsg(); /* both blocks full */
    ErrorHandlerFake_Install(nullptr);

    WriteMaxMsg();
    WriteMaxMsg();

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogBlockStoreRotation, ARecordTheStoreKeepsEndsTheRunSoTheNextRefusalIsReportedAgain)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    WriteMaxMsg();
    WriteMaxMsg(); /* both blocks full */
    ErrorHandlerFake_Install(nullptr);
    WriteMaxMsg(); /* refused */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store); /* block 00 drained and disposed */
    WriteMaxMsg(); /* kept */

    WriteMaxMsg(); /* refused */

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogBlockStoreRotation, ARotationThatFailedOnceIsNotRetried)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */

    FileFake_FailNextOpen(file);
    LONGS_EQUAL(
        SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED,
        SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg))
    ); /* Acquire on block 01 rejected */

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
}

TEST(SolidSyslogBlockStoreRotation, AnEarlierReadBlockWhoseSizeFailsOnResumeFreezesTheStore)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    SolidSyslogBlockStore_Destroy(store);
    RestartDevice();
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailOpenAfter(file, 1); /* the write block opens; the read block behind it does not */

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    UseForTheFirstTime(store);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_SIZE_FAILED);
}

TEST(SolidSyslogBlockStoreRotation, AnEarlierReadBlockWhoseFileSizeFailsOnReadFreezesTheStore)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_OLDEST, 3);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    WriteMaxMsg(); /* block 02 - the device's handle is now on this block */
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store); /* block 00 drained and disposed; 01 is read next, unmeasured */
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextSize(file);

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_SIZE_FAILED);
}

TEST(SolidSyslogBlockStoreRotation, AnEarlierReadBlockWhoseSizeFailsOnReadFreezesTheStore)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_OLDEST, 3);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    WriteMaxMsg(); /* block 02 - the device's handle is now on this block */
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store); /* block 00 drained and disposed; 01 is read next, unmeasured */
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextOpen(file);

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_SIZE_FAILED);
}

TEST(SolidSyslogBlockStoreRotation, AFailedEvictionFreezesTheStore)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextDelete(file);

    WriteMaxMsg(); /* block 02 - the discard of 00 fails */

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_DISPOSE_FAILED);
}

TEST(SolidSyslogBlockStoreRotation, AWriteThatFreezesTheStoreReturnsFalse)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    FileFake_FailNextDelete(file);

    /* False, with the store now transient, is what sends the record directly. */
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
    CHECK_TRUE(SolidSyslogStore_IsTransient(store));
}

TEST(SolidSyslogBlockStoreRotation, AFailedEvictionLeavesTheOldestBlockOnTheDevice)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    FileFake_FailNextDelete(file);
    WriteMaxMsg(); /* block 02 - the discard of 00 fails */

    WriteMaxMsg();

    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

/* The record is appended before the oldest block is evicted, so an eviction
 * that fails finds the record already on the device. */
TEST(SolidSyslogBlockStoreRotation, ARecordThatEvictsIsOnTheDeviceBeforeTheOldestBlockGoes)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    FileFake_FailNextDelete(file);

    WriteMaxMsg(); /* block 02 - the discard of 00 fails */

    size_t size = 0U;
    CHECK_TRUE(SolidSyslogBlockDevice_Size(device, 2, &size));
    LONGS_EQUAL(ONE_MAX_MSG_RECORD, size);
}

TEST(SolidSyslogBlockStoreRotation, AFailedDisposeOfADrainedBlockFreezesTheStore)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* rotates to block 01 */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextDelete(file);

    SolidSyslogStore_MarkSent(store); /* block 00 drained - its dispose fails */

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_DISPOSE_FAILED);
}

TEST(SolidSyslogBlockStoreRotation, AFailedDisposeOfADrainedBlockOnRotationFreezesTheStore)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);
    WriteMaxMsg(); /* block 00, also the write block */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store); /* drained, but still the write block */
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextDelete(file);

    WriteMaxMsg(); /* rotates; block 00's dispose fails */

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_DISPOSE_FAILED);
}

enum
{
    CONTENT_REGION_MAX = 2 + 2 + SOLIDSYSLOG_MAX_MESSAGE_SIZE /* magic + length + body */
};

static int SpySealRecordCallCount;
static bool spySealSucceeds;
static uint8_t sealContentData[CONTENT_REGION_MAX];
static uint16_t sealContentLength;
static uint16_t sealHeaderLength;

static bool SpySealRecord(struct SolidSyslogSecurityPolicy* self, const struct SolidSyslogSecurityRecord* record)
{
    (void) self;
    SpySealRecordCallCount++;
    sealContentLength = record->ContentLength;
    sealHeaderLength = record->HeaderLength;
    memcpy(sealContentData, record->Content, record->ContentLength);
    return spySealSucceeds;
}

static int SpyOpenRecordCallCount;
static int spyOpenRejections; /* how many of the next opens the policy refuses */
static int spyOpenCouldNotRuns; /* then how many it cannot run */
static uint8_t openContentData[CONTENT_REGION_MAX];
static uint16_t openContentLength;
static uint16_t openHeaderLength;

static enum SolidSyslogSecurityPolicyOpenResult SpyOpenRecord(
    struct SolidSyslogSecurityPolicy* self,
    const struct SolidSyslogSecurityRecord* record
)
{
    (void) self;
    SpyOpenRecordCallCount++;
    openContentLength = record->ContentLength;
    openHeaderLength = record->HeaderLength;
    memcpy(openContentData, record->Content, record->ContentLength);

    enum SolidSyslogSecurityPolicyOpenResult result = SOLIDSYSLOG_SECURITY_POLICY_OPEN_OPENED;
    if (spyOpenRejections > 0)
    {
        spyOpenRejections--;
        result = SOLIDSYSLOG_SECURITY_POLICY_OPEN_REJECTED;
    }
    else if (spyOpenCouldNotRuns > 0)
    {
        spyOpenCouldNotRuns--;
        result = SOLIDSYSLOG_SECURITY_POLICY_OPEN_COULD_NOT_RUN;
    }
    else
    {
        /* Opens. */
    }
    return result;
}

static struct SolidSyslogSecurityPolicy spyPolicy = {
    0,
    SpySealRecord,
    SpyOpenRecord,
};

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreIntegrity, BlockDeviceTestBase)
{
    struct SolidSyslogStore* store = nullptr;
    char maxMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};

    void setup() override
    {
        setupBlockDeviceFakes();
        SpySealRecordCallCount  = 0;
        spySealSucceeds = true;
        sealContentLength  = 0;
        sealHeaderLength  = 0;
        memset(sealContentData, 0, sizeof(sealContentData));
        SpyOpenRecordCallCount   = 0;
        spyOpenRejections   = 0;
        spyOpenCouldNotRuns = 0;
        openContentLength   = 0;
        openHeaderLength   = 0;
        memset(openContentData, 0, sizeof(openContentData));
        CreateStore();
    }

    void teardown() override
    {
        SolidSyslogBlockStore_Destroy(store);
        teardownBlockDeviceFakes();
    }

    void CreateStore()
    {
        struct SolidSyslogBlockStoreConfig config = DEFAULT_CONFIG;
        config.BlockDevice    = device;
        config.SecurityPolicy = &spyPolicy;
        store = SolidSyslogBlockStore_Create(&config);
    }

    /* A restart: the store resumes from what is on the device. */
    void RecreateStore()
    {
        SolidSyslogBlockStore_Destroy(store);
        CreateStore();
    }

    /* Blocks of one largest record, the first written and sent, so that the
     * next write of maxMsg takes block 01 and disposes of the drained block 00
     * after it. The policy will not seal that record, and the dispose fails. */
    void PrepareAWriteWhoseSealAndRotationBothFail()
    {
        memset(maxMsg, 'A', sizeof(maxMsg));
        SolidSyslogBlockStore_Destroy(store);
        EnsureDeviceBlockSize(sizeof(maxMsg) + TEST_RECORD_OVERHEAD);
        CreateStore();
        SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)); /* block 00, full */
        char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
        size_t bytesRead = 0U;
        SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
        SolidSyslogStore_MarkSent(store); /* block 00 drained */
        spySealSucceeds = false;
        FileFake_FailNextDelete(file);
    }

    /* Two records, then the first's length byte damaged on the media under
     * the running store: 5 with bit 3 flipped reads 13, a record that ends
     * inside the second one. */
    void WriteTwoRecordsAndDamageTheFirstLength() const
    {
        SolidSyslogStore_Write(store, "first", 5);
        SolidSyslogStore_Write(store, "second", 6);
        SolidSyslogFile_Open(file, "/tmp/test_store00.log");
        uint8_t damagedLength = 13;
        SolidSyslogFile_SeekTo(file, 2);
        SolidSyslogFile_Write(file, &damagedLength, 1);
        SolidSyslogFile_Close(file);
    }
};

// clang-format on

TEST(SolidSyslogBlockStoreIntegrity, WriteCallsSealRecord)
{
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    CALLED_FUNCTION(SpySealRecord, ONCE);
}

TEST(SolidSyslogBlockStoreIntegrity, ASealThePolicyRefusesReportsTheRecordWasNotKept)
{
    ErrorHandlerFake_Install(nullptr);
    spySealSucceeds = false;

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_WRITE_FAILED,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_SEAL_FAILED
    );
}

/* Nothing was appended, so the record is lost and not left to the sender,
 * whatever then becomes of the rotation the write had made. */
TEST(SolidSyslogBlockStoreIntegrity, ARecordThePolicyWouldNotSealIsLostEvenWhenFinishingTheRotationFreezesTheStore)
{
    PrepareAWriteWhoseSealAndRotationBothFail();

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_LOST, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
}

TEST(SolidSyslogBlockStoreIntegrity, ARecordThePolicyWouldNotSealIsReportedEvenWhenFinishingTheRotationFreezesTheStore)
{
    PrepareAWriteWhoseSealAndRotationBothFail();
    ErrorHandlerFake_Install(nullptr);

    SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg));

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
    CHECK_ERROR_EVENT_AT(
        0,
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_FROZEN,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_DISPOSE_FAILED
    );
    CHECK_ERROR_EVENT_AT(
        1,
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_WRITE_FAILED,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_SEAL_FAILED
    );
}

TEST(SolidSyslogBlockStoreIntegrity, ARunOfSealsThePolicyRefusesIsReportedOnce)
{
    ErrorHandlerFake_Install(nullptr);
    spySealSucceeds = false;

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogBlockStoreIntegrity, ARecordTheStoreKeepsEndsTheRunSoTheNextSealFailureIsReportedAgain)
{
    ErrorHandlerFake_Install(nullptr);
    spySealSucceeds = false;
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    spySealSucceeds = true;
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    spySealSucceeds = false;
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogBlockStoreIntegrity, SealRecordReceivesContentRegionAndHeaderSplit)
{
    enum
    {
        MAGIC_SIZE = 2,
        LENGTH_SIZE = 2,
        HEADER_SIZE = MAGIC_SIZE + LENGTH_SIZE,
        REGION_SIZE = HEADER_SIZE + TEST_DATA_LEN
    };

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    LONGS_EQUAL(REGION_SIZE, sealContentLength);

    /* magic|length is the cleartext header; message is the body */
    LONGS_EQUAL(HEADER_SIZE, sealHeaderLength);

    BYTES_EQUAL(0xA5, sealContentData[0]);
    BYTES_EQUAL(0x5A, sealContentData[1]);

    MEMCMP_EQUAL(TEST_DATA, sealContentData + HEADER_SIZE, TEST_DATA_LEN);
}

TEST(SolidSyslogBlockStoreIntegrity, ReadCallsOpenRecord)
{
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    CALLED_FUNCTION(SpyOpenRecord, ONCE);
}

TEST(SolidSyslogBlockStoreIntegrity, OpenRecordReceivesContentRegionAndHeaderSplit)
{
    enum
    {
        MAGIC_SIZE = 2,
        LENGTH_SIZE = 2,
        HEADER_SIZE = MAGIC_SIZE + LENGTH_SIZE,
        REGION_SIZE = HEADER_SIZE + TEST_DATA_LEN
    };

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    LONGS_EQUAL(REGION_SIZE, openContentLength);

    /* magic|length is the cleartext header; message is the body */
    LONGS_EQUAL(HEADER_SIZE, openHeaderLength);

    BYTES_EQUAL(0xA5, openContentData[0]);
    BYTES_EQUAL(0x5A, openContentData[1]);

    MEMCMP_EQUAL(TEST_DATA, openContentData + HEADER_SIZE, TEST_DATA_LEN);
}

TEST(SolidSyslogBlockStoreIntegrity, ARecordThePolicyRejectsIsSteppedOverToTheNext)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    spyOpenRejections = 1;

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    MEMCMP_EQUAL("second", buf, 6);
}

/* Nothing marks a rejected record on the device, so it is verified again. */
TEST(SolidSyslogBlockStoreIntegrity, ARejectedRecordIsVerifiedAgainAfterARestart)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    spyOpenRejections = 1;
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    RecreateStore();
    spyOpenRejections = 1;
    SpyOpenRecordCallCount = 0;

    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    MEMCMP_EQUAL("second", buf, 6);
    CALLED_FUNCTION(SpyOpenRecord, TWICE);
}

/* With the rejected record unmarked, the resume scan stops on it, and the
 * records behind it that were sent are met by the read rather than the scan. */
TEST(SolidSyslogBlockStoreIntegrity, ASentRecordBehindARejectedOneIsNotDeliveredAgainAfterARestart)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    spyOpenRejections = 1;
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    RecreateStore();
    spyOpenRejections = 1;

    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
}

/* The policy rejects a record whose length byte is damaged so that the record
 * it describes still lies within the block. That length is part of what the
 * policy refused to vouch for, so nothing may be written where it points. */
TEST(SolidSyslogBlockStoreIntegrity, ARejectedRecordWithADamagedLengthLeavesTheNextRecordUntouched)
{
    WriteTwoRecordsAndDamageTheFirstLength();
    spyOpenRejections = 1;

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    /* The second record, byte for byte as it was written. */
    const uint8_t secondRecord[] = {0xA5, 0x5A, 0x06, 0x00, 's', 'e', 'c', 'o', 'n', 'd', 0xF0};
    uint8_t onMedia[sizeof(secondRecord)] = {};
    CHECK_TRUE(SolidSyslogBlockDevice_Read(device, 0, 10, onMedia, sizeof(onMedia)));
    MEMCMP_EQUAL(secondRecord, onMedia, sizeof(onMedia));
}

/* Stepped past by the length the policy refused, the cursor lands inside the
 * second record: the rejection is reported, and the corruption it leads to
 * joins the same run. */
TEST(SolidSyslogBlockStoreIntegrity, ARejectedRecordWithADamagedLengthIsReportedOnceAndEndsTheBlock)
{
    WriteTwoRecordsAndDamageTheFirstLength();
    spyOpenRejections = 1;
    ErrorHandlerFake_Install(nullptr);

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_RECORD_DISCARDED,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_RECORD_REJECTED
    );
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreIntegrity, ARejectedRecordIsReportedAsDiscarded)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    spyOpenRejections = 1;
    ErrorHandlerFake_Install(nullptr);

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_RECORD_DISCARDED,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_RECORD_REJECTED
    );
}

TEST(SolidSyslogBlockStoreIntegrity, ARunOfRejectedRecordsIsReportedOnce)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    SolidSyslogStore_Write(store, "third", 5);
    spyOpenRejections = 2;
    ErrorHandlerFake_Install(nullptr);

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogBlockStoreIntegrity, ARecordThatReadsCleanlyEndsTheRunSoTheNextRejectionIsReportedAgain)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    SolidSyslogStore_Write(store, "third", 5);
    SolidSyslogStore_Write(store, "fourth", 6);
    ErrorHandlerFake_Install(nullptr);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    spyOpenRejections = 1;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    spyOpenRejections = 1;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
}

TEST(SolidSyslogBlockStoreIntegrity, ARecordThePolicyCouldNotOpenIsNotSteppedOver)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    spyOpenCouldNotRuns = 1;

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
}

TEST(SolidSyslogBlockStoreIntegrity, ARecordThePolicyCouldNotOpenIsReadOnceItCanRun)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    spyOpenCouldNotRuns = 1;
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    MEMCMP_EQUAL("first", buf, 5);
}

TEST(SolidSyslogBlockStoreIntegrity, ARecordThePolicyCouldNotOpenIsNotReportedAsDiscarded)
{
    SolidSyslogStore_Write(store, "first", 5);
    spyOpenCouldNotRuns = 1;
    ErrorHandlerFake_Install(nullptr);

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CALLED_FAKE(ErrorHandlerFake_Handle, NEVER);
}

TEST(SolidSyslogBlockStoreIntegrity, ARecordThePolicyCouldNotOpenDoesNotEndARunOfRejections)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    SolidSyslogStore_Write(store, "third", 5);
    ErrorHandlerFake_Install(nullptr);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    spyOpenRejections = 1;
    spyOpenCouldNotRuns = 1;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    spyOpenRejections = 1;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CALLED_FAKE(ErrorHandlerFake_Handle, ONCE);
}

TEST(SolidSyslogBlockStoreIntegrity, TheResumeScanStepsOverSentRecordsWithoutOpeningThem)
{
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);
    SpyOpenRecordCallCount = 0;

    RecreateStore();
    UseForTheFirstTime(store);

    CALLED_FUNCTION(SpyOpenRecord, NEVER);
}

/* Records as the Null policy lays them out: magic, length, body, sent flag. */
static const uint8_t HELLO_UNSENT[] = {0xA5, 0x5A, 0x05, 0x00, 'h', 'e', 'l', 'l', 'o', 0xFF};
static const uint8_t HELLO_SENT[] = {0xA5, 0x5A, 0x05, 0x00, 'h', 'e', 'l', 'l', 'o', 0x00};
static const uint8_t HELLO_BAD_MAGIC[] = {0x00, 0x5A, 0x05, 0x00, 'h', 'e', 'l', 'l', 'o', 0xFF};
static const uint8_t WORLD_UNSENT[] = {0xA5, 0x5A, 0x05, 0x00, 'w', 'o', 'r', 'l', 'd', 0xFF};
/* Whole but for its sent flag: what a power cut before the last byte of an
 * append leaves, with the flag's place past the end of the block. */
static const uint8_t WORLD_FLAGLESS[] = {0xA5, 0x5A, 0x05, 0x00, 'w', 'o', 'r', 'l', 'd'};

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreCorruption, BlockDeviceTestBase)
{
    struct SolidSyslogStore* store = nullptr;

    void setup() override
    {
        setupBlockDeviceFakes();
    }

    void teardown() override
    {
        SolidSyslogBlockStore_Destroy(store);
        teardownBlockDeviceFakes();
    }

    void WriteRawBytes(const char* path, const void* data, size_t size) const
    {
        SolidSyslogFile_Open(file, path);
        SolidSyslogFile_Write(file, data, size);
        SolidSyslogFile_Close(file);
    }

    /* A block holding two records, as a run that wrote the second after the
     * first leaves it. */
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- the two records are positional; distinct semantics
    void WriteRawRecords(const char* path, const void* first, size_t firstSize, const void* second, size_t secondSize) const
    {
        SolidSyslogFile_Open(file, path);
        SolidSyslogFile_Write(file, first, firstSize);
        SolidSyslogFile_Write(file, second, secondSize);
        SolidSyslogFile_Close(file);
    }

    void CreateStore()
    {
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        store = SolidSyslogBlockStore_Create(&config);
    }
};

// clang-format on

TEST(SolidSyslogBlockStoreCorruption, TruncatedMagicHasNoUnsent)
{
    uint8_t oneByte = 0xA5;
    WriteRawBytes("/tmp/test_store00.log", &oneByte, 1);
    CreateStore();
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreCorruption, BadMagicHasNoUnsent)
{
    uint8_t badMagic[] = {0x00, 0x00, 0x05, 0x00, 'h', 'e', 'l', 'l', 'o', 0xFF};
    WriteRawBytes("/tmp/test_store00.log", badMagic, sizeof(badMagic));
    CreateStore();
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreCorruption, TruncatedLengthHasNoUnsent)
{
    uint8_t truncatedHeader[] = {0xA5, 0x5A, 0x05};
    WriteRawBytes("/tmp/test_store00.log", truncatedHeader, sizeof(truncatedHeader));
    CreateStore();
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreCorruption, ZeroLengthRecordHasNoUnsent)
{
    uint8_t zeroLength[] = {0xA5, 0x5A, 0x00, 0x00, 0xFF};
    WriteRawBytes("/tmp/test_store00.log", zeroLength, sizeof(zeroLength));
    CreateStore();
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

/* Releases before 0.4.0 flagged a record the policy rejected as discarded.
 * Nothing writes the flag now; one left on the media still reads as finished
 * with, so the record is not offered again. */
TEST(SolidSyslogBlockStoreCorruption, ARecordAnOlderReleaseDiscardedHasNoUnsent)
{
    uint8_t discarded[] = {0xA5, 0x5A, 0x05, 0x00, 'h', 'e', 'l', 'l', 'o', 0x0F};
    WriteRawBytes("/tmp/test_store00.log", discarded, sizeof(discarded));
    CreateStore();
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreCorruption, ATruncatedRecordDoesNotFreezeTheStore)
{
    /* What a power cut mid-append leaves: the record runs past the end of the
     * block, which is damaged data, not a failing device. */
    uint8_t truncatedBody[] = {0xA5, 0x5A, 0x05, 0x00, 'h', 'e'};
    WriteRawBytes("/tmp/test_store00.log", truncatedBody, sizeof(truncatedBody));

    CreateStore();
    UseForTheFirstTime(store);

    CHECK_FALSE(SolidSyslogStore_IsTransient(store));
}

TEST(SolidSyslogBlockStoreCorruption, ACorruptRecordIsReportedAsDiscarded)
{
    WriteRawBytes("/tmp/test_store00.log", WORLD_FLAGLESS, sizeof(WORLD_FLAGLESS));
    ErrorHandlerFake_Install(nullptr);

    CreateStore();
    UseForTheFirstTime(store);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_RECORD_DISCARDED,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_RECORD_CORRUPT
    );
}

TEST(SolidSyslogBlockStoreCorruption, RecordsWrittenAfterAFlaglessRecordAreDelivered)
{
    WriteRawBytes("/tmp/test_store00.log", WORLD_FLAGLESS, sizeof(WORLD_FLAGLESS));
    CreateStore();

    SolidSyslogStore_Write(store, "second", 6);

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    MEMCMP_EQUAL("second", buf, 6);
}

TEST(SolidSyslogBlockStoreCorruption, AFlaglessRecordBehindAnUnsentOneIsNotOffered)
{
    /* The scan stops at the unsent "hello", short of the flagless "world". */
    WriteRawRecords(
        "/tmp/test_store00.log",
        HELLO_UNSENT,
        sizeof(HELLO_UNSENT),
        WORLD_FLAGLESS,
        sizeof(WORLD_FLAGLESS)
    );
    CreateStore();
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
}

TEST(SolidSyslogBlockStoreCorruption, RecordsWrittenAfterAFlaglessRecordBehindAnUnsentOneAreDelivered)
{
    /* The scan stops at the unsent "hello", short of the flagless "world"; a
     * write into that block would start where world's flag belongs. */
    WriteRawRecords(
        "/tmp/test_store00.log",
        HELLO_UNSENT,
        sizeof(HELLO_UNSENT),
        WORLD_FLAGLESS,
        sizeof(WORLD_FLAGLESS)
    );
    CreateStore();
    SolidSyslogStore_Write(store, "second", 6);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    MEMCMP_EQUAL("second", buf, 6);
}

TEST(SolidSyslogBlockStoreCorruption, RecordsWrittenAfterAFlaglessRecordAreDeliveredWhenReadingAnEarlierBlock)
{
    WriteRawBytes("/tmp/test_store00.log", HELLO_UNSENT, sizeof(HELLO_UNSENT));
    WriteRawBytes("/tmp/test_store01.log", WORLD_FLAGLESS, sizeof(WORLD_FLAGLESS));
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.MaxBlocks = 3; /* room for the block the closed one forces, without discarding block 00 */
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, "second", 6);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    MEMCMP_EQUAL("second", buf, 6);
}

TEST(SolidSyslogBlockStoreCorruption, NothingIsUnsentOnceTheReadMeetsAFlaglessRecordInTheWriteBlock)
{
    WriteRawRecords(
        "/tmp/test_store00.log",
        HELLO_UNSENT,
        sizeof(HELLO_UNSENT),
        WORLD_FLAGLESS,
        sizeof(WORLD_FLAGLESS)
    );
    CreateStore();
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreCorruption, ACorruptHeaderInAnEarlierBlockDoesNotCloseTheWriteBlock)
{
    WriteRawBytes("/tmp/test_store00.log", HELLO_BAD_MAGIC, sizeof(HELLO_BAD_MAGIC));
    WriteRawBytes("/tmp/test_store01.log", WORLD_UNSENT, sizeof(WORLD_UNSENT));
    /* At two blocks, a write the closed block forces into a third is turned away. */
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.GetDiscardPolicy = AnswersNewest;
    store = SolidSyslogBlockStore_Create(&config);

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, "second", 6));
}

TEST(SolidSyslogBlockStoreCorruption, TheBlockAfterACorruptOneIsScannedForItsFirstUnsent)
{
    WriteRawBytes("/tmp/test_store00.log", HELLO_BAD_MAGIC, sizeof(HELLO_BAD_MAGIC));
    WriteRawRecords("/tmp/test_store01.log", HELLO_SENT, sizeof(HELLO_SENT), WORLD_UNSENT, sizeof(WORLD_UNSENT));
    CreateStore();

    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    MEMCMP_EQUAL("world", buf, 5);
}

TEST(SolidSyslogBlockStoreCorruption, TruncatedBodyHasNoUnsent)
{
    /* valid magic + length=5, but only 2 bytes of body, no integrity or sent flag */
    uint8_t truncatedBody[] = {0xA5, 0x5A, 0x05, 0x00, 'h', 'e'};
    WriteRawBytes("/tmp/test_store00.log", truncatedBody, sizeof(truncatedBody));
    CreateStore();
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
}

TEST(SolidSyslogBlockStoreCorruption, ValidRecordBeforeCorruptionIsReadable)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.SecurityPolicy = SolidSyslogCrc16Policy_Create();
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, "first", 5);
    SolidSyslogStore_Write(store, "second", 6);
    SolidSyslogBlockStore_Destroy(store);

    /* Corrupt the second record's body */
    enum
    {
        MAGIC = 2,
        LENGTH = 2,
        FIRST_BODY = 5,
        CRC = 2,
        SENT = 1,
        SECOND_RECORD_BODY_OFFSET = MAGIC + LENGTH + FIRST_BODY + CRC + SENT + MAGIC + LENGTH
    };

    SolidSyslogFile_Open(file, "/tmp/test_store00.log");
    uint8_t corrupt = 0xFF;
    SolidSyslogFile_SeekTo(file, SECOND_RECORD_BODY_OFFSET);
    SolidSyslogFile_Write(file, &corrupt, 1);
    SolidSyslogFile_Close(file);

    /* Re-open: first record is valid, second is corrupt */
    store = SolidSyslogBlockStore_Create(&config);
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 0U;

    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    LONGS_EQUAL(5, bytesRead);
    MEMCMP_EQUAL("first", buf, 5);
}

TEST(SolidSyslogBlockStoreCorruption, IntegrityFailureReadReturnsFalse)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.SecurityPolicy = SolidSyslogCrc16Policy_Create();
    store = SolidSyslogBlockStore_Create(&config);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    SolidSyslogBlockStore_Destroy(store);

    /* Corrupt one byte of the body in the stored record */
    SolidSyslogFile_Open(file, "/tmp/test_store00.log");
    uint8_t corrupt = 0xFF;
    SolidSyslogFile_SeekTo(file, 4); /* offset past magic(2) + length(2) */
    SolidSyslogFile_Write(file, &corrupt, 1);
    SolidSyslogFile_Close(file);

    store = SolidSyslogBlockStore_Create(&config);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
}

TEST(SolidSyslogBlockStoreCorruption, InvalidLengthReadReturnsFalse)
{
    /* Write many records to make the file large enough that a bogus length
     * doesn't hit EOF - the length check must reject it explicitly */
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    store = SolidSyslogBlockStore_Create(&config);

    char largeMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(largeMsg, 'X', sizeof(largeMsg));
    SolidSyslogStore_Write(store, largeMsg, sizeof(largeMsg));
    SolidSyslogStore_Write(store, largeMsg, sizeof(largeMsg));
    SolidSyslogBlockStore_Destroy(store);

    /* Overwrite the length field of the first record (bytes 2-3) */
    SolidSyslogFile_Open(file, "/tmp/test_store00.log");
    uint16_t badLength = SOLIDSYSLOG_MAX_MESSAGE_SIZE + 1;
    SolidSyslogFile_SeekTo(file, 2);
    SolidSyslogFile_Write(file, &badLength, 2);
    SolidSyslogFile_Close(file);

    store = SolidSyslogBlockStore_Create(&config);
    char buf[TEST_BUF_SIZE];
    size_t bytesRead = 0U;
    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreCorruptionRecovery, BlockDeviceTestBase)
{
    static const size_t RECORD_OVERHEAD      = 7; /* 2 (magic) + 2 (length) + 2 (crc) + 1 (sent) */
    static const size_t ONE_MAX_MSG_RECORD   = SOLIDSYSLOG_MAX_MESSAGE_SIZE + RECORD_OVERHEAD;
    static const size_t TWO_MAX_MSG_RECORDS  = 2 * ONE_MAX_MSG_RECORD;

    struct SolidSyslogStore* store = nullptr;
    struct SolidSyslogSecurityPolicy* policy = nullptr;
    char maxMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    enum SolidSyslogDiscardPolicy configuredPolicy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST;

    void setup() override
    {
        setupBlockDeviceFakes();
        policy = SolidSyslogCrc16Policy_Create();
        memset(maxMsg, 'A', sizeof(maxMsg));
    }

    void teardown() override
    {
        SolidSyslogBlockStore_Destroy(store);
        teardownBlockDeviceFakes();
    }

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- maxBlockSize and maxBlocks have distinct semantics
    void CreateWithMaxBlockSize(size_t maxBlockSize,
                               enum SolidSyslogDiscardPolicy discardPolicy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST,
                               size_t maxBlocks = 2)
    {
        EnsureDeviceBlockSize(maxBlockSize);
        struct SolidSyslogBlockStoreConfig config = DEFAULT_CONFIG;
        config.BlockDevice     = device;
        config.MaxBlocks        = maxBlocks;
        config.SecurityPolicy  = policy;
        configuredPolicy       = discardPolicy;
        config.GetDiscardPolicy = AnswersConfiguredPolicy;
        config.DiscardPolicyContext = &configuredPolicy;
        store = SolidSyslogBlockStore_Create(&config);
    }

    void WriteMaxMsg()
    {
        SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg));
    }

    void CorruptByteAt(const char* path, size_t offset, uint8_t corrupt) const
    {
        SolidSyslogFile_Open(file, path);
        SolidSyslogFile_SeekTo(file, offset);
        SolidSyslogFile_Write(file, &corrupt, 1);
        SolidSyslogFile_Close(file);
    }

    void CorruptFirstRecordBody(const char* path) const
    {
        CorruptByteAt(path, 4, 0xFF);
    }

    /* A header that will not parse: the rest of the block cannot be stepped over. */
    void CorruptFirstRecordMagic(const char* path) const
    {
        CorruptByteAt(path, 0, 0x00);
    }

    void CorruptSecondRecordMagic(const char* path) const
    {
        CorruptByteAt(path, ONE_MAX_MSG_RECORD, 0x00);
    }

    /* Two one-record blocks, the first's record damaged so the policy rejects
     * it, under a discard policy that never evicts. */
    void RestartUnderNewestWithBlock00sOnlyRecordDamaged()
    {
        CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
        WriteMaxMsg(); /* block 00 */
        WriteMaxMsg(); /* block 01 */
        SolidSyslogBlockStore_Destroy(store);
        CorruptFirstRecordBody("/tmp/test_store00.log");
        CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    }

    /* A full two-record block 00 whose second record's header is damaged, so
     * the read gives up the rest of the block, under a discard policy that
     * never evicts. */
    void RestartUnderNewestWithBlock00sSecondRecordDamaged()
    {
        CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
        WriteMaxMsg();
        WriteMaxMsg(); /* block 00 is full */
        SolidSyslogBlockStore_Destroy(store);
        CorruptSecondRecordMagic("/tmp/test_store00.log");
        CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    }
};

// clang-format on

TEST(SolidSyslogBlockStoreCorruptionRecovery, ReadSkipsCorruptOlderBlockToNextBlock)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char firstMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(firstMsg, 'B', sizeof(firstMsg));
    SolidSyslogStore_Write(store, firstMsg, sizeof(firstMsg)); /* block 00 */

    WriteMaxMsg(); /* block 01 */
    SolidSyslogBlockStore_Destroy(store);

    CorruptFirstRecordBody("/tmp/test_store00.log");

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD);

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    LONGS_EQUAL(SOLIDSYSLOG_MAX_MESSAGE_SIZE, bytesRead);
    BYTES_EQUAL('A', buf[0]);
}

TEST(SolidSyslogBlockStoreCorruptionRecovery, ARejectedRecordBehindTheWriteBlockCostsOnlyItself)
{
    CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS);
    WriteMaxMsg();
    WriteMaxMsg(); /* block 00 is full */
    char newMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(newMsg, 'N', sizeof(newMsg));
    SolidSyslogStore_Write(store, newMsg, sizeof(newMsg)); /* block 01 */
    SolidSyslogBlockStore_Destroy(store);

    CorruptFirstRecordBody("/tmp/test_store00.log");

    CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS);

    /* The second record of block 00 is read, not the first of block 01. */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    BYTES_EQUAL('A', buf[0]);
}

TEST(SolidSyslogBlockStoreCorruptionRecovery, CorruptWriteBlockRotatesOnNextWrite)
{
    /* Use a block size that fits two records - the first write leaves space,
     * so rotation on the second write proves corruption forced it */
    CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS);
    WriteMaxMsg(); /* block 00 - partially filled */
    SolidSyslogBlockStore_Destroy(store);

    CorruptFirstRecordMagic("/tmp/test_store00.log");

    CreateWithMaxBlockSize(TWO_MAX_MSG_RECORDS);

    /* Block 00 has space but is corrupt - write should rotate to block 01 */
    char newMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    memset(newMsg, 'N', sizeof(newMsg));
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, newMsg, sizeof(newMsg)));
    CHECK_TRUE(SolidSyslogFile_Exists(file, "/tmp/test_store01.log"));
}

/* The read steps past a rejected record that ends its block, so nothing in
 * the block remains to deliver. Under Newest no rotation evicts it, so if it
 * is not disposed of when the read leaves it, it is held for good. */
TEST(SolidSyslogBlockStoreCorruptionRecovery, ABlockWhoseLastRecordWasRejectedIsDisposedOfOnceTheReadHasLeftIt)
{
    RestartUnderNewestWithBlock00sOnlyRecordDamaged();

    /* Block 00's record is rejected and stepped past; block 01's is delivered. */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

/* With the dead block gone the store is one block of two, so the write that
 * fills block 01 and rotates is kept rather than refused. */
TEST(SolidSyslogBlockStoreCorruptionRecovery, AWriteThatNeedsARotationIsKeptOnceTheBlockTheReadLeftIsGone)
{
    RestartUnderNewestWithBlock00sOnlyRecordDamaged();
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));
}

/* The read gives up the rest of a block behind the write block at a header
 * that will not parse. What it gave up is reported lost, so nothing in the
 * block remains to deliver and it goes the same way. */
TEST(SolidSyslogBlockStoreCorruptionRecovery, ABlockTheReadAbandonedIsDisposedOfOnceTheReadHasLeftIt)
{
    RestartUnderNewestWithBlock00sSecondRecordDamaged();
    WriteMaxMsg(); /* block 00 is corrupt, so this opens block 01 */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead); /* block 00's first record */
    SolidSyslogStore_MarkSent(store);
    CHECK_TRUE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead)); /* block 01's */

    CHECK_FALSE(SolidSyslogFile_Exists(file, "/tmp/test_store00.log"));
}

TEST(SolidSyslogBlockStoreCorruptionRecovery, AFailedDisposeOfABlockTheReadHasLeftFreezesTheStore)
{
    RestartUnderNewestWithBlock00sOnlyRecordDamaged();
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextDelete(file);

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);

    /* The rejected record is reported first, then the freeze. */
    CALLED_FAKE(ErrorHandlerFake_Handle, TWICE);
    CHECK_ERROR_EVENT(
        SOLIDSYSLOG_SEVERITY_ERROR,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_FROZEN,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_DISPOSE_FAILED
    );
}

/* The freeze is the only report: the loss the read was giving up on is not
 * reported after it, and the write block is left as it was. */
TEST(
    SolidSyslogBlockStoreCorruptionRecovery,
    AFailedDisposeOfABlockTheReadAbandonedFreezesTheStoreAndReportsNothingElse
)
{
    RestartUnderNewestWithBlock00sSecondRecordDamaged();
    WriteMaxMsg(); /* block 01 */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextDelete(file);

    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead); /* abandons block 00 */

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_DISPOSE_FAILED);
}

/* Resuming abandons a corrupt oldest block before the first read. A dispose
 * that fails there freezes the store, which does not go on to the write block. */
TEST(SolidSyslogBlockStoreCorruptionRecovery, AFailedDisposeWhileResumingPastACorruptBlockFreezesTheStoreOnce)
{
    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    WriteMaxMsg(); /* block 00 */
    WriteMaxMsg(); /* block 01 */
    SolidSyslogBlockStore_Destroy(store);
    CorruptFirstRecordMagic("/tmp/test_store00.log");
    ErrorHandlerFake_Install(nullptr);
    FileFake_FailNextDelete(file);

    CreateWithMaxBlockSize(ONE_MAX_MSG_RECORD, SOLIDSYSLOG_DISCARD_POLICY_NEWEST);
    UseForTheFirstTime(store);

    CHECK_STORE_FROZEN(SOLIDSYSLOG_BLOCK_STORE_ERROR_DISPOSE_FAILED);
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreCapacity, BlockDeviceTestBase)
{
    static const size_t ONE_MAX_MSG_RECORD = SOLIDSYSLOG_MAX_MESSAGE_SIZE + TEST_RECORD_OVERHEAD;

    struct SolidSyslogStore* store = nullptr;
    char maxMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};
    enum SolidSyslogDiscardPolicy configuredPolicy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST;

    void setup() override
    {
        setupBlockDeviceFakes();
        memset(maxMsg, 'A', sizeof(maxMsg));
    }

    void teardown() override
    {
        if (store != nullptr) { SolidSyslogBlockStore_Destroy(store); }
        teardownBlockDeviceFakes();
    }

    void CreateDefault()
    {
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        store = SolidSyslogBlockStore_Create(&config);
    }

    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- maxBlockSize is a byte size, maxBlocks is a count; distinct semantics
    void CreateWithCapacity(size_t maxBlockSize, size_t maxBlocks,
                            enum SolidSyslogDiscardPolicy policy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST)
    {
        EnsureDeviceBlockSize(maxBlockSize);
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        config.MaxBlocks      = maxBlocks;
        configuredPolicy = policy;
        config.GetDiscardPolicy = AnswersConfiguredPolicy;
        config.DiscardPolicyContext = &configuredPolicy;
        store                = SolidSyslogBlockStore_Create(&config);
    }

    void WriteMaxMsg()
    {
        SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg));
    }

    /* Two blocks under HALT, each holding one record with SLACK bytes spare,
     * then a third write the full store refuses. Answers that write's result. */
    static const size_t SLACK = 100;
    enum SolidSyslogStoreWriteResult FillUnderHaltAndRefuseAWrite()
    {
        CreateWithCapacity(ONE_MAX_MSG_RECORD + SLACK, 2, SOLIDSYSLOG_DISCARD_POLICY_HALT);
        WriteMaxMsg();
        WriteMaxMsg();
        return SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg));
    }
};

// clang-format on

/* Given maxBlocks x maxBlockSize configured,
 * When GetTotalBytes is queried,
 * Then it returns the product. */
TEST(SolidSyslogBlockStoreCapacity, GetTotalBytesReturnsMaxBlocksTimesMaxBlockSize)
{
    CreateDefault();
    LONGS_EQUAL(TEST_MAX_BLOCKS * TEST_MAX_BLOCK_SIZE, SolidSyslogStore_GetTotalBytes(store));
}

TEST(SolidSyslogBlockStoreCapacity, GetTotalBytesScalesWithConfig)
{
    CreateWithCapacity(10000, 3);
    LONGS_EQUAL(3 * 10000, SolidSyslogStore_GetTotalBytes(store));
}

TEST(SolidSyslogBlockStoreCapacity, TotalBytesDerivesFromDeviceBlockSize)
{
    EnsureDeviceBlockSize(8192);
    CreateDefault();
    LONGS_EQUAL(TEST_MAX_BLOCKS * 8192, SolidSyslogStore_GetTotalBytes(store));
}

/* Given an empty store,
 * When GetUsedBytes is queried,
 * Then it returns 0. */
TEST(SolidSyslogBlockStoreCapacity, GetUsedBytesIsZeroOnEmptyStore)
{
    CreateDefault();
    LONGS_EQUAL(0, SolidSyslogStore_GetUsedBytes(store));
}

/* Given an empty store,
 * When records totalling X bytes are written,
 * Then GetUsedBytes returns X (including record overhead). */
TEST(SolidSyslogBlockStoreCapacity, GetUsedBytesTracksOneWrite)
{
    CreateDefault();
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    LONGS_EQUAL(TEST_DATA_LEN + TEST_RECORD_OVERHEAD, SolidSyslogStore_GetUsedBytes(store));
}

TEST(SolidSyslogBlockStoreCapacity, GetUsedBytesCountsClosedBlocksAtFullSize)
{
    /* Tight maxBlockSize so a single max-msg record fills a block; second write
     * rotates. Closed block contributes maxBlockSize regardless of slack. */
    CreateWithCapacity(ONE_MAX_MSG_RECORD, 3);
    WriteMaxMsg(); /* block 0 fills */
    WriteMaxMsg(); /* rotates to block 1 */

    LONGS_EQUAL(ONE_MAX_MSG_RECORD + ONE_MAX_MSG_RECORD, SolidSyslogStore_GetUsedBytes(store));
}

/* Given a full store with SOLIDSYSLOG_DISCARD_POLICY_OLDEST,
 * When the oldest block is discarded,
 * Then GetUsedBytes drops by one block size. */
TEST(SolidSyslogBlockStoreCapacity, GetUsedBytesDropsOnDiscardOldest)
{
    CreateWithCapacity(ONE_MAX_MSG_RECORD, 2);
    WriteMaxMsg(); /* block 0 full */
    WriteMaxMsg(); /* block 1 full, at maxBlocks */

    LONGS_EQUAL(2 * ONE_MAX_MSG_RECORD, SolidSyslogStore_GetUsedBytes(store));

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN); /* rotates to block 2, discards block 0 */

    /* 1 closed block (block 1) + active block holds one small record. */
    LONGS_EQUAL(ONE_MAX_MSG_RECORD + TEST_DATA_LEN + TEST_RECORD_OVERHEAD, SolidSyslogStore_GetUsedBytes(store));
}

/* Given a store at capacity with SOLIDSYSLOG_DISCARD_POLICY_HALT,
 * When a Write fails for size,
 * Then GetUsedBytes returns total even when the active block has slack. */
TEST(SolidSyslogBlockStoreCapacity, GetUsedBytesIsStickyAtTotalAfterSizeFailure)
{
    /* The next write needs to rotate but can't (HALT, at maxBlocks) - fails for size. */
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, FillUnderHaltAndRefuseAWrite());

    /* Sticky: GetUsedBytes returns total even though the active blocks have slack. */
    LONGS_EQUAL(SolidSyslogStore_GetTotalBytes(store), SolidSyslogStore_GetUsedBytes(store));
}

TEST(SolidSyslogBlockStoreCapacity, GetUsedBytesFollowsOccupancyAgainOnceARefusedStoreIsDrained)
{
    FillUnderHaltAndRefuseAWrite(); /* used bytes pinned at total */

    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE + TEST_RECORD_OVERHEAD];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);

    /* Block 0 is drained and gone; only the write block's one record remains. */
    LONGS_EQUAL(ONE_MAX_MSG_RECORD, SolidSyslogStore_GetUsedBytes(store));
}

TEST(SolidSyslogBlockStoreCapacity, GetUsedBytesFollowsOccupancyAgainOnceARefusedStoreAcceptsARecord)
{
    FillUnderHaltAndRefuseAWrite(); /* used bytes pinned at total */

    configuredPolicy = SOLIDSYSLOG_DISCARD_POLICY_OLDEST;
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_KEPT, SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)));

    /* Block 0 evicted; block 1 closed at full size plus the new write block's record. */
    LONGS_EQUAL((ONE_MAX_MSG_RECORD + SLACK) + ONE_MAX_MSG_RECORD, SolidSyslogStore_GetUsedBytes(store));
}

static int CountThresholdCrossingsCallCount;
static size_t thresholdReturnValue;

static size_t ReturnsConfiguredThreshold(void* context)
{
    (void) context;
    return thresholdReturnValue;
}

static void CountThresholdCrossings(void* context)
{
    (void) context;
    CountThresholdCrossingsCallCount++;
}

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStoreCapacityThreshold, BlockDeviceTestBase)
{
    struct SolidSyslogStore* store = nullptr;

    void setup() override
    {
        setupBlockDeviceFakes();
        CountThresholdCrossingsCallCount = 0;
        thresholdReturnValue   = 0;
        memset(maxMsg, 'A', sizeof(maxMsg));
    }

    void teardown() override
    {
        if (store != nullptr) { SolidSyslogBlockStore_Destroy(store); }
        teardownBlockDeviceFakes();
    }

    void CreateWithThreshold(size_t threshold, SolidSyslogStoreThresholdCallback onCrossed = CountThresholdCrossings)
    {
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        config.GetCapacityThreshold              = ReturnsConfiguredThreshold;
        config.OnThresholdCrossed                = onCrossed;
        thresholdReturnValue                     = threshold;
        store                                    = SolidSyslogBlockStore_Create(&config);
    }

    /* Two blocks under HALT with a 100% threshold, each block holding one
     * max-size record with SLACK bytes spare, then a third write the full
     * store refuses: the sticky bit engages and the threshold fires once. */
    static const size_t MAX_MSG_RECORD = SOLIDSYSLOG_MAX_MESSAGE_SIZE + TEST_RECORD_OVERHEAD;
    static const size_t SLACK          = 100;
    char maxMsg[SOLIDSYSLOG_MAX_MESSAGE_SIZE] = {};

    void WriteMaxMsg()
    {
        SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg));
    }

    void FillUnderHaltAtHundredPercentAndRefuseAWrite()
    {
        EnsureDeviceBlockSize(MAX_MSG_RECORD + SLACK);
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        config.MaxBlocks            = 2;
        config.GetDiscardPolicy     = AnswersHalt;
        config.GetCapacityThreshold = ReturnsConfiguredThreshold;
        config.OnThresholdCrossed   = CountThresholdCrossings;
        thresholdReturnValue        = 2 * (MAX_MSG_RECORD + SLACK);
        store                       = SolidSyslogBlockStore_Create(&config);

        WriteMaxMsg(); /* fills block 0 partially */
        WriteMaxMsg(); /* fills block 1 partially */
        WriteMaxMsg(); /* refused, sticky engages - fires once */
    }
};

// clang-format on

/* Given a threshold below the size of a single record's overhead,
 * When a write makes used-bytes cross the threshold,
 * Then onThresholdCrossed fires. */
TEST(SolidSyslogBlockStoreCapacityThreshold, FiresOnRisingEdgeCrossing)
{
    CreateWithThreshold(TEST_DATA_LEN);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    CALLED_FUNCTION(CountThresholdCrossings, ONCE);
}

/* Given usage already above threshold,
 * When subsequent writes keep usage above threshold,
 * Then onThresholdCrossed fires only on the rising edge. */
TEST(SolidSyslogBlockStoreCapacityThreshold, FiresOnceWhileUsageStaysAbove)
{
    CreateWithThreshold(TEST_DATA_LEN);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN); /* crosses */
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN); /* still above */
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN); /* still above */
    CALLED_FUNCTION(CountThresholdCrossings, ONCE);
}

/* Given DISCARD_OLDEST and a threshold sitting in the last block,
 * When writes cross the threshold, a discard drops usage below it, then writes cross again,
 * Then onThresholdCrossed fires twice. */
TEST(SolidSyslogBlockStoreCapacityThreshold, ReArmsAfterFallingEdgeOnDiscardOldest)
{
    static const size_t TWO_RECORDS = 2 * MAX_MSG_RECORD;

    EnsureDeviceBlockSize(TWO_RECORDS);
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.MaxBlocks = 2;
    config.GetCapacityThreshold = ReturnsConfiguredThreshold;
    config.OnThresholdCrossed = CountThresholdCrossings;
    /* Threshold sits between 3 and 4 records: 4-records crosses, 3-records is below. */
    thresholdReturnValue = (3 * MAX_MSG_RECORD) + 1;
    store = SolidSyslogBlockStore_Create(&config);

    SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)); /* block 0: 1 record */
    SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)); /* block 0: 2 records (full) */
    SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)); /* rotate; block 1: 1 record (3 total) */
    SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)); /* block 1: 2 records (4 total) - fires */
    SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)); /* rotate+discard block 0 -> 3 records (below) */
    SolidSyslogStore_Write(store, maxMsg, sizeof(maxMsg)); /* block 2: 2 records (4 total) - fires again */

    CALLED_FUNCTION(CountThresholdCrossings, TWICE);
}

/* Given usage above the threshold in a block whose records are all sent,
 * When the next write takes a new block and the drained one is disposed of,
 * Then onThresholdCrossed does not fire again: the new record was on the
 * device before the drained block went, so usage never fell below. */
TEST(SolidSyslogBlockStoreCapacityThreshold, DoesNotFireAgainWhenADrainedBlockGoesAfterTheRecordThatReplacedIt)
{
    EnsureDeviceBlockSize(MAX_MSG_RECORD);
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.MaxBlocks = 4;
    config.GetCapacityThreshold = ReturnsConfiguredThreshold;
    config.OnThresholdCrossed = CountThresholdCrossings;
    thresholdReturnValue = MAX_MSG_RECORD;
    store = SolidSyslogBlockStore_Create(&config);
    WriteMaxMsg(); /* block 0 full - fires */
    char buf[SOLIDSYSLOG_MAX_MESSAGE_SIZE];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store); /* block 0 drained, and still the write block */

    WriteMaxMsg(); /* block 1 full, then block 0 disposed of */

    CALLED_FUNCTION(CountThresholdCrossings, ONCE);
}

/* Given getCapacityThreshold returns 0,
 * When usage rises arbitrarily,
 * Then onThresholdCrossed never fires. */
TEST(SolidSyslogBlockStoreCapacityThreshold, DoesNotFireWhenThresholdIsZero)
{
    CreateWithThreshold(0);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    CALLED_FUNCTION(CountThresholdCrossings, NEVER);
}

/* Given getCapacityThreshold is NULL but onThresholdCrossed is configured,
 * When usage rises arbitrarily,
 * Then onThresholdCrossed never fires (and the library does not deref a NULL function). */
TEST(SolidSyslogBlockStoreCapacityThreshold, DoesNotFireWhenThresholdFunctionIsNull)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.GetCapacityThreshold = nullptr;
    config.OnThresholdCrossed = CountThresholdCrossings;
    store = SolidSyslogBlockStore_Create(&config);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CALLED_FUNCTION(CountThresholdCrossings, NEVER);
}

static void* capturedThresholdFunctionContext;
static void* capturedThresholdCallbackContext;

static size_t CaptureThresholdFunctionContext(void* context)
{
    capturedThresholdFunctionContext = context;
    return thresholdReturnValue;
}

static void CaptureThresholdCallbackContext(void* context)
{
    capturedThresholdCallbackContext = context;
}

/* Given thresholdContext wired at config time,
 * When getCapacityThreshold and onThresholdCrossed are invoked,
 * Then both receive the configured context. */
TEST(SolidSyslogBlockStoreCapacityThreshold, ContextIsPassedToBothCallbacks)
{
    int sentinel = 0;
    capturedThresholdFunctionContext = nullptr;
    capturedThresholdCallbackContext = nullptr;
    struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
    config.GetCapacityThreshold = CaptureThresholdFunctionContext;
    config.OnThresholdCrossed = CaptureThresholdCallbackContext;
    config.ThresholdContext = &sentinel;
    thresholdReturnValue = TEST_DATA_LEN;
    store = SolidSyslogBlockStore_Create(&config);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    POINTERS_EQUAL(&sentinel, capturedThresholdFunctionContext);
    POINTERS_EQUAL(&sentinel, capturedThresholdCallbackContext);
}

/* Given a failed Write has already engaged the sticky 100% bit,
 * When subsequent Writes also fail for size,
 * Then onThresholdCrossed does not fire again. */
TEST(SolidSyslogBlockStoreCapacityThreshold, StickyHundredPercentDoesNotRefireThreshold)
{
    FillUnderHaltAtHundredPercentAndRefuseAWrite();

    WriteMaxMsg(); /* fails again - must not refire */
    WriteMaxMsg(); /* fails again - must not refire */

    CALLED_FUNCTION(CountThresholdCrossings, ONCE);
}

TEST(SolidSyslogBlockStoreCapacityThreshold, FiresAgainWhenARefusedStoreIsDrainedAndRefusesAgain)
{
    FillUnderHaltAtHundredPercentAndRefuseAWrite();

    char buf[MAX_MSG_RECORD];
    size_t bytesRead = 0U;
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store);
    SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead);
    SolidSyslogStore_MarkSent(store); /* block 0 drained and gone - re-arms */

    WriteMaxMsg(); /* rotates; the sent-out block 1 is disposed */
    WriteMaxMsg(); /* rotates; at maxBlocks again */
    WriteMaxMsg(); /* refused again - fires again */

    CALLED_FUNCTION(CountThresholdCrossings, TWICE);
}

/* Given current usage well below threshold,
 * When getCapacityThreshold starts returning a value the current usage already exceeds,
 * Then onThresholdCrossed fires on the next Write. */
TEST(SolidSyslogBlockStoreCapacityThreshold, FiresWhenThresholdDropsBelowCurrentUsage)
{
    static const size_t HIGH_THRESHOLD = 1000000;
    static const size_t LOW_THRESHOLD = 1;

    CreateWithThreshold(HIGH_THRESHOLD);
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);
    CALLED_FUNCTION(CountThresholdCrossings, NEVER); /* still well below threshold */

    thresholdReturnValue = LOW_THRESHOLD; /* threshold drops below current usage */
    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CALLED_FUNCTION(CountThresholdCrossings, ONCE);
}

/* Given persisted store contents already at-or-above threshold,
 * When the integrator calls SolidSyslogBlockStore_Create,
 * Then onThresholdCrossed fires once during Create. */
TEST(SolidSyslogBlockStoreCapacityThreshold, FiresAtFirstUseWhenResumedUsageAboveThreshold)
{
    {
        struct SolidSyslogBlockStoreConfig preConfig = MakeConfig(device);
        struct SolidSyslogStore* preStore = SolidSyslogBlockStore_Create(&preConfig);
        SolidSyslogStore_Write(preStore, TEST_DATA, TEST_DATA_LEN);
        SolidSyslogBlockStore_Destroy(preStore);
    }

    /* setup() reset CountThresholdCrossingsCallCount to 0 - any fire here is from this store's first use. */
    CreateWithThreshold(TEST_DATA_LEN);
    UseForTheFirstTime(store);

    CALLED_FUNCTION(CountThresholdCrossings, ONCE);
}

TEST(SolidSyslogBlockStoreCapacityThreshold, ACrossingIsRaisedAsAnEvent)
{
    ErrorHandlerFake_Install(nullptr);
    CreateWithThreshold(TEST_DATA_LEN);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_THRESHOLD_CROSSED,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_THRESHOLD_CROSSED
    );
}

static int eventsRaisedWhenCallbackFired;

static void NoteEventsRaised(void* context)
{
    (void) context;
    eventsRaisedWhenCallbackFired = ErrorHandlerFake_HandleCallCount();
}

TEST(SolidSyslogBlockStoreCapacityThreshold, TheEventIsRaisedBeforeTheCallbackFires)
{
    ErrorHandlerFake_Install(nullptr);
    eventsRaisedWhenCallbackFired = -1;
    CreateWithThreshold(TEST_DATA_LEN, NoteEventsRaised);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    LONGS_EQUAL(1, eventsRaisedWhenCallbackFired);
}

TEST(SolidSyslogBlockStoreCapacityThreshold, ACrossingIsRaisedWithoutACallbackToFire)
{
    ErrorHandlerFake_Install(nullptr);
    CreateWithThreshold(TEST_DATA_LEN, nullptr);

    SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN);

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_WARNING,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_STORE_THRESHOLD_CROSSED,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_THRESHOLD_CROSSED
    );
}

/* ------------------------------------------------------------------
 * Pool - prove SOLIDSYSLOG_BLOCK_STORE_POOL_SIZE caps live instances
 * and overflow resolves to the shared SolidSyslogNullStore. Generic
 * pool mechanics (per-probe lock, stale-handle warning) are covered
 * by SolidSyslogPoolAllocatorTest.cpp.
 * ----------------------------------------------------------------*/

// clang-format off
TEST_GROUP_BASE(SolidSyslogBlockStorePool, BlockDeviceTestBase)
{
    struct SolidSyslogStore* pooled[SOLIDSYSLOG_BLOCK_STORE_POOL_SIZE] = {};
    struct SolidSyslogStore* overflow                                   = nullptr;
    /* Slots taken in the sibling pools the store draws on. Released in
     * teardown, so a failed assertion cannot leave them taken. */
    struct SolidSyslogRecordStore*   siblingRecordStores[SOLIDSYSLOG_BLOCK_STORE_POOL_SIZE]   = {};
    struct SolidSyslogBlockSequence* siblingBlockSequences[SOLIDSYSLOG_BLOCK_STORE_POOL_SIZE] = {};

    void setup() override
    {
        setupBlockDeviceFakes();
    }

    void teardown() override
    {
        for (auto*& slot : pooled)
        {
            SolidSyslogBlockStore_Destroy(slot);
            slot = nullptr;
        }
        SolidSyslogBlockStore_Destroy(overflow);
        overflow = nullptr;
        ReleaseSiblingSlots();
        teardownBlockDeviceFakes();
    }

    void TakeEveryRecordStoreSlot()
    {
        for (auto*& slot : siblingRecordStores)
        {
            slot = SolidSyslogRecordStore_Create(SolidSyslogNullSecurityPolicy_Get());
        }
    }

    void TakeEveryBlockSequenceSlot()
    {
        struct SolidSyslogBlockSequenceConfig blockConfig = {};
        for (auto*& slot : siblingBlockSequences)
        {
            slot = SolidSyslogBlockSequence_Create(&blockConfig);
        }
    }

    void ReleaseSiblingSlots()
    {
        for (auto*& slot : siblingRecordStores)
        {
            SolidSyslogRecordStore_Destroy(slot);
            slot = nullptr;
        }
        for (auto*& slot : siblingBlockSequences)
        {
            SolidSyslogBlockSequence_Destroy(slot);
            slot = nullptr;
        }
    }

    struct SolidSyslogStore* MakeStore()
    {
        struct SolidSyslogBlockStoreConfig config = MakeConfig(device);
        return SolidSyslogBlockStore_Create(&config);
    }

    void FillPool()
    {
        for (auto*& slot : pooled)
        {
            slot = MakeStore();
        }
    }
};

// clang-format on

TEST(SolidSyslogBlockStorePool, OverflowReportsPoolExhausted)
{
    FillPool();
    ErrorHandlerFake_Install(nullptr);

    overflow = MakeStore();

    CHECK_ERROR_REPORTED_ONCE(
        SOLIDSYSLOG_SEVERITY_CRITICAL,
        &SolidSyslogBlockStoreErrorSource,
        SOLIDSYSLOG_CAT_POOL_EXHAUSTED,
        SOLIDSYSLOG_BLOCK_STORE_ERROR_POOL_EXHAUSTED
    );
}

TEST(SolidSyslogBlockStorePool, FillingPoolThenOverflowResolvesToNullStore)
{
    FillPool();

    overflow = MakeStore();

    /* Overflow resolves to the shared NullStore_Get() - distinct from every
     * pool slot, and the same singleton consumers of SolidSyslogConfig.Store
     * see when no store is wired. */
    CHECK_TEXT(overflow == SolidSyslogNullStore_Get(), "overflow did not resolve to NullStore");
    for (auto* slot : pooled)
    {
        CHECK_TEXT(slot != nullptr, "pool slot was nullptr (FillPool failed?)");
        CHECK_TEXT(slot != SolidSyslogNullStore_Get(), "pool slot collided with NullStore singleton");
        CHECK_TEXT(overflow != slot, "Fallback handle collided with a pool slot");
    }
}

/* The record store and block sequence pools are sized off the same tunable, so
 * the only way to meet one of them full is to have taken its slots directly. */
TEST(SolidSyslogBlockStorePool, ARecordStorePoolWithNoSlotLeftResolvesToNullStore)
{
    TakeEveryRecordStoreSlot();

    overflow = MakeStore();

    POINTERS_EQUAL(SolidSyslogNullStore_Get(), overflow);
}

TEST(SolidSyslogBlockStorePool, ABlockSequencePoolWithNoSlotLeftResolvesToNullStore)
{
    TakeEveryBlockSequenceSlot();

    overflow = MakeStore();

    POINTERS_EQUAL(SolidSyslogNullStore_Get(), overflow);
}

TEST(SolidSyslogBlockStorePool, ACreateRefusedForWantOfASiblingSlotLeavesItsOwnSlotFree)
{
    TakeEveryBlockSequenceSlot();
    overflow = MakeStore();
    ReleaseSiblingSlots();

    FillPool();

    for (auto* slot : pooled)
    {
        CHECK_TEXT(slot != SolidSyslogNullStore_Get(), "a slot stayed taken by the refused Create");
    }
}

TEST(SolidSyslogBlockStorePool, ANullConfigLeavesEverySlotFree)
{
    (void) SolidSyslogBlockStore_Create(nullptr);

    FillPool();

    for (auto* slot : pooled)
    {
        CHECK_TEXT(slot != SolidSyslogNullStore_Get(), "a NULL config kept a pool slot");
    }
}

TEST(SolidSyslogBlockStorePool, ANullBlockDeviceLeavesEverySlotFree)
{
    struct SolidSyslogBlockStoreConfig config = MakeConfig(nullptr);
    (void) SolidSyslogBlockStore_Create(&config);

    FillPool();

    for (auto* slot : pooled)
    {
        CHECK_TEXT(slot != SolidSyslogNullStore_Get(), "a NULL BlockDevice kept a pool slot");
    }
}

TEST(SolidSyslogBlockStorePool, ADeviceOfTooFewBlocksLeavesEverySlotFree)
{
    struct SolidSyslogBlockDevice* small = BlockDeviceFake_Create(TEST_MAX_BLOCK_SIZE);
    BlockDeviceFake_SetBlockCount(3);
    struct SolidSyslogBlockStoreConfig config = MakeConfig(small);
    (void) SolidSyslogBlockStore_Create(&config);

    FillPool();

    for (auto* slot : pooled)
    {
        CHECK_TEXT(slot != SolidSyslogNullStore_Get(), "a device of too few blocks kept a pool slot");
    }
}

TEST(SolidSyslogBlockStorePool, UseAfterDestroyIsCrashSafeViaNullStoreVtable)
{
    /* After Destroy, the slot's vtable is overwritten with NullStore's so
     * Write/Read/etc are safe no-ops rather than NULL-fn-pointer crashes.
     * Pin the contract that Write drops, ReadNextUnsent reports nothing,
     * and the rest of the vtable doesn't crash. */
    struct SolidSyslogStore* store = MakeStore();
    pooled[0] = store; /* keep the handle live so teardown's Destroy hits the same slot - second Destroy is the
                          known-issued-handle case */
    SolidSyslogBlockStore_Destroy(store);
    pooled[0] = nullptr;

    /* Vtable now matches NullStore - Write drops, ReadNextUnsent has nothing. */
    LONGS_EQUAL(SOLIDSYSLOG_STORE_WRITE_NOT_RETAINED, SolidSyslogStore_Write(store, TEST_DATA, TEST_DATA_LEN));
    char buf[TEST_BUF_SIZE] = {};
    size_t bytesRead = 99;
    CHECK_FALSE(SolidSyslogStore_ReadNextUnsent(store, buf, sizeof(buf), &bytesRead));
    LONGS_EQUAL(0, bytesRead);
    CHECK_FALSE(SolidSyslogStore_HasUnsent(store));
    SolidSyslogStore_MarkSent(store); /* no-op */
}
