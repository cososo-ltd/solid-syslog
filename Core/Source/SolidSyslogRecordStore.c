/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogRecordStorePrivate.h"

#include "SolidSyslogBlockDevice.h"
#include "SolidSyslogSecurityPolicyDefinition.h"
#include "SolidSyslogTunables.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

struct SolidSyslogBlockDevice;

enum
{
    MAGIC_SIZE = 2,
    RECORD_LENGTH_SIZE = 2,
    /* The policy authenticates magic|length as the cleartext header (an AEAD
     * policy never encrypts it) and message as the body. */
    CONTENT_HEADER_SIZE = MAGIC_SIZE + RECORD_LENGTH_SIZE,
    SENT_FLAG_SIZE = 1
};

static const uint8_t MAGIC_BYTE_0 = 0xA5U;
static const uint8_t MAGIC_BYTE_1 = 0x5AU;

/* Not 0xFF, so that a record ends on a programmed byte and a flash device
 * can find the end of a block's data by looking for one. A release before
 * 0.5.0 wrote 0xFF, which still reads as unsent: only SENT and the value
 * RecordStore_FlagMarksSentOrDiscarded names mark a record finished with.
 * Clearing this to SENT passes through no value that reads as either. */
static const uint8_t SENT_FLAG_UNSENT = 0xF0U;
static const uint8_t SENT_FLAG_SENT = 0x00U;

/* Each record in the buffer is laid out as
 *   [ magic | length | message | trailer | sentFlag ]
 * The security policy authenticates the content span (magic|length|message),
 * treating magic|length as the header and message as the body, and owns the
 * trailer (TrailerSize bytes). Field-address helpers chain outward from the
 * record's base so the field offsets are stated in one place each. The same
 * chaining shapes the block-offset helpers below. */

/* cppcheck-suppress constParameterPointer -- hands back the storage for the caller to write through. */
static inline uint8_t* RecordStore_MagicAddress(struct SolidSyslogRecordStore* recordStore)
{
    return recordStore->Buffer;
}

static inline uint8_t* RecordStore_LengthAddress(struct SolidSyslogRecordStore* recordStore)
{
    uint8_t* magic = RecordStore_MagicAddress(recordStore);
    return &magic[MAGIC_SIZE];
}

static inline uint8_t* RecordStore_MessageAddress(struct SolidSyslogRecordStore* recordStore)
{
    uint8_t* length = RecordStore_LengthAddress(recordStore);
    return &length[RECORD_LENGTH_SIZE];
}

static inline uint8_t* RecordStore_TrailerAddress(struct SolidSyslogRecordStore* recordStore, size_t dataSize)
{
    uint8_t* message = RecordStore_MessageAddress(recordStore);
    return &message[dataSize];
}

static inline uint8_t* RecordStore_SentFlagAddress(struct SolidSyslogRecordStore* recordStore, size_t dataSize)
{
    uint8_t* trailer = RecordStore_TrailerAddress(recordStore, dataSize);
    return &trailer[recordStore->SecurityPolicy->TrailerSize];
}

static inline uint8_t* RecordStore_ContentAddress(struct SolidSyslogRecordStore* recordStore)
{
    return RecordStore_MagicAddress(recordStore);
}

static inline uint16_t RecordStore_ContentSize(size_t dataSize)
{
    return (uint16_t) ((size_t) MAGIC_SIZE + (size_t) RECORD_LENGTH_SIZE + dataSize);
}

static inline size_t RecordStore_TrailerOffset(size_t recordStart, uint16_t dataLength)
{
    return recordStart + (size_t) MAGIC_SIZE + (size_t) RECORD_LENGTH_SIZE + dataLength;
}

static inline size_t RecordStore_SentFlagOffset(
    const struct SolidSyslogRecordStore* recordStore,
    size_t recordStart,
    uint16_t dataLength
)
{
    return RecordStore_TrailerOffset(recordStart, dataLength) + recordStore->SecurityPolicy->TrailerSize;
}

void SolidSyslogRecordStore_Initialise(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogSecurityPolicy* securityPolicy
)
{
    recordStore->SecurityPolicy = securityPolicy;
    recordStore->HasReadRecord = false;
    recordStore->LastReadBlockIndex = 0;
    recordStore->LastSentFlagOffset = 0;
}

void SolidSyslogRecordStore_Cleanup(struct SolidSyslogRecordStore* recordStore)
{
    /* No owned resources to release. The next SolidSyslogRecordStore_Initialise overwrites every
     * field, so leave the slot's bytes alone - clearing them would be
     * write-then-overwrite churn. */
    (void) recordStore;
}

size_t SolidSyslogRecordStore_RecordSize(const struct SolidSyslogRecordStore* recordStore, uint16_t dataLength)
{
    return (size_t) MAGIC_SIZE + (size_t) RECORD_LENGTH_SIZE + dataLength + recordStore->SecurityPolicy->TrailerSize +
           (size_t) SENT_FLAG_SIZE;
}

static inline bool RecordStore_AssembleRecord(
    struct SolidSyslogRecordStore* recordStore,
    const void* data,
    size_t size
);

enum SolidSyslogRecordStoreAppendResult SolidSyslogRecordStore_Append(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    const void* data,
    size_t dataSize
)
{
    enum SolidSyslogRecordStoreAppendResult result = SOLIDSYSLOG_RECORD_STORE_APPEND_SEAL_FAILED;
    if (RecordStore_AssembleRecord(recordStore, data, dataSize))
    {
        bool appended = SolidSyslogBlockDevice_Append(
            blockDevice,
            blockIndex,
            recordStore->Buffer,
            SolidSyslogRecordStore_RecordSize(recordStore, (uint16_t) dataSize)
        );
        result = appended ? SOLIDSYSLOG_RECORD_STORE_APPEND_SUCCEEDED : SOLIDSYSLOG_RECORD_STORE_APPEND_DEVICE_FAILED;
    }
    return result;
}

static inline bool RecordStore_AssembleRecord(struct SolidSyslogRecordStore* recordStore, const void* data, size_t size)
{
    RecordStore_MagicAddress(recordStore)[0] = MAGIC_BYTE_0;
    RecordStore_MagicAddress(recordStore)[1] = MAGIC_BYTE_1;

    /* Length is packed little-endian into the byte buffer - the on-disk
     * format is LE regardless of host (every supported target is LE; an
     * explicit pack keeps that invariant readable and side-steps MISRA
     * 21.15 which forbids memcpy between incompatible essential types). */
    uint16_t length = (uint16_t) size;
    uint8_t* lengthBytes = RecordStore_LengthAddress(recordStore);
    lengthBytes[0] = (uint8_t) (length & 0xFFU);
    lengthBytes[1] = (uint8_t) ((length >> 8) & 0xFFU);
    (void) memcpy(RecordStore_MessageAddress(recordStore), data, size);

    struct SolidSyslogSecurityRecord record = {
        RecordStore_ContentAddress(recordStore),
        RecordStore_ContentSize(size),
        CONTENT_HEADER_SIZE,
        RecordStore_TrailerAddress(recordStore, size)
    };
    bool sealed = recordStore->SecurityPolicy->SealRecord(recordStore->SecurityPolicy, &record);

    *RecordStore_SentFlagAddress(recordStore, size) = SENT_FLAG_UNSENT;
    return sealed;
}

static enum SolidSyslogRecordStoreReadResult RecordStore_ReadAndValidateRecord(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    size_t dataSize,
    uint16_t* length
);
static inline bool RecordStore_RecordExtentIsKnown(enum SolidSyslogRecordStoreReadResult result);
static inline void RecordStore_CopyRecordData(
    struct SolidSyslogRecordStore* recordStore,
    uint16_t length,
    void* dst,
    size_t maxSize,
    size_t* bytesRead
);
// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- blockIndex / offset are positional fields of the just-read record; distinct semantics
static inline void RecordStore_RememberCurrentRecord(
    struct SolidSyslogRecordStore* recordStore,
    size_t blockIndex,
    size_t offset,
    uint16_t length
);

// NOLINTEND(bugprone-easily-swappable-parameters)

enum SolidSyslogRecordStoreReadResult SolidSyslogRecordStore_Read(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    size_t dataSize,
    void* dst,
    size_t maxSize,
    size_t* bytesRead
)
{
    uint16_t length = 0U;

    *bytesRead = 0;

    enum SolidSyslogRecordStoreReadResult result =
        RecordStore_ReadAndValidateRecord(recordStore, blockDevice, blockIndex, offset, dataSize, &length);

    if (RecordStore_RecordExtentIsKnown(result))
    {
        RecordStore_RememberCurrentRecord(recordStore, blockIndex, offset, length);
    }

    if (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED)
    {
        RecordStore_CopyRecordData(recordStore, length, dst, maxSize, bytesRead);
    }

    return result;
}

/* A record whose header read and validated has a length, so it can be stepped
 * over whether or not the policy accepted it. */
static inline bool RecordStore_RecordExtentIsKnown(enum SolidSyslogRecordStoreReadResult result)
{
    return (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED) || (result == SOLIDSYSLOG_RECORD_STORE_READ_REJECTED) ||
           (result == SOLIDSYSLOG_RECORD_STORE_READ_FINISHED_WITH);
}

static inline enum SolidSyslogRecordStoreReadResult RecordStore_ReadSpan(
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    void* buf,
    size_t count,
    size_t dataSize
);
static enum SolidSyslogRecordStoreReadResult RecordStore_ReadRecordExtent(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    size_t dataSize,
    uint16_t* length
);
static enum SolidSyslogRecordStoreReadResult RecordStore_ReadHeader(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    size_t dataSize,
    uint16_t* length
);
static inline bool RecordStore_ValidateHeader(struct SolidSyslogRecordStore* recordStore, uint16_t* length);
static inline bool RecordStore_SpanIsWithinData(size_t offset, size_t count, size_t dataSize);
static inline bool RecordStore_RecordIsWithinData(
    const struct SolidSyslogRecordStore* recordStore,
    size_t offset,
    uint16_t length,
    size_t dataSize
);
static inline bool RecordStore_FlagReadsFinishedWith(struct SolidSyslogRecordStore* recordStore, uint16_t length);
static inline bool RecordStore_FlagMarksSentOrDiscarded(uint8_t flag);
static inline enum SolidSyslogRecordStoreReadResult RecordStore_OpenRecord(
    struct SolidSyslogRecordStore* recordStore,
    uint16_t length
);

/* A record is read only once it is known to lie whole within the block's data,
 * so one cut short - what a power cut mid-append leaves - is corrupt rather
 * than a device failure. The flag is read with the trailer: a record already
 * marked is finished with, and the policy is not asked about it. */
static enum SolidSyslogRecordStoreReadResult RecordStore_ReadAndValidateRecord(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    size_t dataSize,
    uint16_t* length
)
{
    enum SolidSyslogRecordStoreReadResult result =
        RecordStore_ReadRecordExtent(recordStore, blockDevice, blockIndex, offset, dataSize, length);

    if (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED)
    {
        result = RecordStore_ReadSpan(
            blockDevice,
            blockIndex,
            offset + (size_t) CONTENT_HEADER_SIZE,
            RecordStore_MessageAddress(recordStore),
            *length,
            dataSize
        );
    }

    if (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED)
    {
        result = RecordStore_ReadSpan(
            blockDevice,
            blockIndex,
            RecordStore_TrailerOffset(offset, *length),
            RecordStore_TrailerAddress(recordStore, *length),
            recordStore->SecurityPolicy->TrailerSize + (size_t) SENT_FLAG_SIZE,
            dataSize
        );
    }

    if ((result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED) && RecordStore_FlagReadsFinishedWith(recordStore, *length))
    {
        result = SOLIDSYSLOG_RECORD_STORE_READ_FINISHED_WITH;
    }

    if (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED)
    {
        result = RecordStore_OpenRecord(recordStore, *length);
    }

    return result;
}

static inline bool RecordStore_FlagReadsFinishedWith(struct SolidSyslogRecordStore* recordStore, uint16_t length)
{
    return RecordStore_FlagMarksSentOrDiscarded(*RecordStore_SentFlagAddress(recordStore, length));
}

/* Exact values only: a flag a power cut left half-written reads as unsent, so
 * the record is sent again rather than lost. */
static inline bool RecordStore_FlagMarksSentOrDiscarded(uint8_t flag)
{
    /* Written by releases before 0.4.0 for a record the policy rejected, and
     * still read as finished with. Nothing writes it now. */
    const uint8_t discarded = 0x0FU;

    return (flag == SENT_FLAG_SENT) || (flag == discarded);
}

/* The header, and that the record it describes lies whole within the data. */
static enum SolidSyslogRecordStoreReadResult RecordStore_ReadRecordExtent(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    size_t dataSize,
    uint16_t* length
)
{
    enum SolidSyslogRecordStoreReadResult result =
        RecordStore_ReadHeader(recordStore, blockDevice, blockIndex, offset, dataSize, length);

    if (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED)
    {
        result = RecordStore_RecordIsWithinData(recordStore, offset, *length, dataSize)
                     ? SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED
                     : SOLIDSYSLOG_RECORD_STORE_READ_CORRUPT;
    }

    return result;
}

/* The header alone: enough to know where the record ends. */
static enum SolidSyslogRecordStoreReadResult RecordStore_ReadHeader(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    size_t dataSize,
    uint16_t* length
)
{
    enum SolidSyslogRecordStoreReadResult result = SOLIDSYSLOG_RECORD_STORE_READ_END_OF_DATA;

    if (offset < dataSize)
    {
        result = RecordStore_ReadSpan(
            blockDevice,
            blockIndex,
            offset,
            RecordStore_ContentAddress(recordStore),
            CONTENT_HEADER_SIZE,
            dataSize
        );
    }

    if (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED)
    {
        result = RecordStore_ValidateHeader(recordStore, length) ? SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED
                                                                 : SOLIDSYSLOG_RECORD_STORE_READ_CORRUPT;
    }

    return result;
}

/* Whole through its sent flag. A record that runs past the data is one a power
 * cut cut short, and its flag byte is where the next record now starts. */
// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- offset and dataSize are a position and a bound; distinct semantics
static inline bool RecordStore_RecordIsWithinData(
    const struct SolidSyslogRecordStore* recordStore,
    size_t offset,
    uint16_t length,
    size_t dataSize
)
{
    return RecordStore_SpanIsWithinData(offset, SolidSyslogRecordStore_RecordSize(recordStore, length), dataSize);
}

// NOLINTEND(bugprone-easily-swappable-parameters)

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- offset, count and dataSize are a position, a length and a bound; distinct semantics
static inline enum SolidSyslogRecordStoreReadResult RecordStore_ReadSpan(
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t offset,
    void* buf,
    size_t count,
    size_t dataSize
)
{
    enum SolidSyslogRecordStoreReadResult result = SOLIDSYSLOG_RECORD_STORE_READ_CORRUPT;

    if (RecordStore_SpanIsWithinData(offset, count, dataSize))
    {
        result = SolidSyslogBlockDevice_Read(blockDevice, blockIndex, offset, buf, count)
                     ? SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED
                     : SOLIDSYSLOG_RECORD_STORE_READ_DEVICE_FAILED;
    }

    return result;
}

static inline bool RecordStore_SpanIsWithinData(size_t offset, size_t count, size_t dataSize)
{
    return (offset + count) <= dataSize;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

static inline bool RecordStore_IsMagicValid(struct SolidSyslogRecordStore* recordStore)
{
    return (RecordStore_MagicAddress(recordStore)[0] == MAGIC_BYTE_0) &&
           (RecordStore_MagicAddress(recordStore)[1] == MAGIC_BYTE_1);
}

static inline uint16_t RecordStore_RecordLength(struct SolidSyslogRecordStore* recordStore)
{
    /* Little-endian unpack - see AssembleRecord for the format invariant. */
    const uint8_t* lengthBytes = RecordStore_LengthAddress(recordStore);
    return (uint16_t) (((uint16_t) lengthBytes[0]) | (((uint16_t) lengthBytes[1]) << 8));
}

/* The store never writes a record of no bytes, so one on the media is damaged. */
static inline bool RecordStore_IsValidLength(uint16_t length)
{
    return (length > 0U) && (length <= SOLIDSYSLOG_MAX_MESSAGE_SIZE);
}

static inline bool RecordStore_ValidateHeader(struct SolidSyslogRecordStore* recordStore, uint16_t* length)
{
    bool valid = RecordStore_IsMagicValid(recordStore);

    if (valid)
    {
        *length = RecordStore_RecordLength(recordStore);
        valid = RecordStore_IsValidLength(*length);
    }

    return valid;
}

static inline enum SolidSyslogRecordStoreReadResult RecordStore_OpenRecord(
    struct SolidSyslogRecordStore* recordStore,
    uint16_t length
)
{
    struct SolidSyslogSecurityRecord record = {
        RecordStore_ContentAddress(recordStore),
        RecordStore_ContentSize(length),
        CONTENT_HEADER_SIZE,
        RecordStore_TrailerAddress(recordStore, length)
    };
    enum SolidSyslogSecurityPolicyOpenResult opened =
        recordStore->SecurityPolicy->OpenRecord(recordStore->SecurityPolicy, &record);
    enum SolidSyslogRecordStoreReadResult result = SOLIDSYSLOG_RECORD_STORE_READ_COULD_NOT_OPEN;

    if (opened == SOLIDSYSLOG_SECURITY_POLICY_OPEN_OPENED)
    {
        result = SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED;
    }
    else if (opened == SOLIDSYSLOG_SECURITY_POLICY_OPEN_REJECTED)
    {
        result = SOLIDSYSLOG_RECORD_STORE_READ_REJECTED;
    }
    else
    {
        /* No verdict: the record is kept. */
    }

    return result;
}

static inline size_t RecordStore_BoundedSize(uint16_t length, size_t maxSize)
{
    return (length < maxSize) ? length : maxSize;
}

static inline void RecordStore_CopyRecordData(
    struct SolidSyslogRecordStore* recordStore,
    uint16_t length,
    void* dst,
    size_t maxSize,
    size_t* bytesRead
)
{
    size_t copySize = RecordStore_BoundedSize(length, maxSize);
    (void) memcpy(dst, RecordStore_MessageAddress(recordStore), copySize);
    *bytesRead = copySize;
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- blockIndex / offset are positional fields of the just-read record; distinct semantics
static inline void RecordStore_RememberCurrentRecord(
    struct SolidSyslogRecordStore* recordStore,
    size_t blockIndex,
    size_t offset,
    uint16_t length
)
{
    recordStore->LastReadBlockIndex = blockIndex;
    recordStore->LastSentFlagOffset = RecordStore_SentFlagOffset(recordStore, offset, length);
    recordStore->HasReadRecord = true;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

static inline bool RecordStore_WriteSentFlag(
    const struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice
);

enum SolidSyslogRecordStoreMarkResult SolidSyslogRecordStore_MarkLastReadAsSent(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t* nextCursor
)
{
    enum SolidSyslogRecordStoreMarkResult result = SOLIDSYSLOG_RECORD_STORE_MARK_NOTHING_READ;

    if (recordStore->HasReadRecord)
    {
        result = SOLIDSYSLOG_RECORD_STORE_MARK_DEVICE_FAILED;

        if (RecordStore_WriteSentFlag(recordStore, blockDevice))
        {
            *nextCursor = recordStore->LastSentFlagOffset + (size_t) SENT_FLAG_SIZE;
            recordStore->HasReadRecord = false;
            result = SOLIDSYSLOG_RECORD_STORE_MARK_SUCCEEDED;
        }
    }

    return result;
}

static inline bool RecordStore_WriteSentFlag(
    const struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice
)
{
    uint8_t flag = SENT_FLAG_SENT;
    return SolidSyslogBlockDevice_WriteAt(
        blockDevice,
        recordStore->LastReadBlockIndex,
        recordStore->LastSentFlagOffset,
        &flag,
        SENT_FLAG_SIZE
    );
}

size_t SolidSyslogRecordStore_StepPastLastRead(struct SolidSyslogRecordStore* recordStore)
{
    recordStore->HasReadRecord = false;
    return recordStore->LastSentFlagOffset + (size_t) SENT_FLAG_SIZE;
}

void SolidSyslogRecordStore_ForgetLastRead(struct SolidSyslogRecordStore* recordStore)
{
    recordStore->HasReadRecord = false;
}

static bool RecordStore_AdvancePastSentRecord(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t* cursor,
    size_t blockSize,
    enum SolidSyslogRecordStoreScanResult* scanned
);
static inline enum SolidSyslogRecordStoreReadResult RecordStore_IsRecordSentOrDiscarded(
    const struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t recordStart,
    uint16_t length,
    size_t blockSize,
    bool* finishedWith
);
static inline void RecordStore_SkipRecord(
    const struct SolidSyslogRecordStore* recordStore,
    size_t* cursor,
    uint16_t length
);

size_t SolidSyslogRecordStore_FindFirstUnsent(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t blockSize,
    enum SolidSyslogRecordStoreScanResult* scanned
)
{
    size_t cursor = 0U;
    bool scanning = true;
    *scanned = SOLIDSYSLOG_RECORD_STORE_SCAN_CLEAN;

    while (scanning && (cursor < blockSize))
    {
        scanning = RecordStore_AdvancePastSentRecord(recordStore, blockDevice, blockIndex, &cursor, blockSize, scanned);
    }

    return cursor;
}

static bool RecordStore_AdvancePastSentRecord(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t* cursor,
    size_t blockSize,
    enum SolidSyslogRecordStoreScanResult* scanned
)
{
    uint16_t length = 0U;
    bool finishedWith = false;
    bool advanced = false;
    /* The flag says whether the record is still wanted; only a read of a wanted
     * record verifies it, so the policy is not run over records already sent. */
    enum SolidSyslogRecordStoreReadResult result =
        RecordStore_ReadRecordExtent(recordStore, blockDevice, blockIndex, *cursor, blockSize, &length);

    if (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED)
    {
        result = RecordStore_IsRecordSentOrDiscarded(
            recordStore,
            blockDevice,
            blockIndex,
            *cursor,
            length,
            blockSize,
            &finishedWith
        );
    }

    if (result == SOLIDSYSLOG_RECORD_STORE_READ_DEVICE_FAILED)
    {
        *cursor = blockSize;
        *scanned = SOLIDSYSLOG_RECORD_STORE_SCAN_DEVICE_FAILED;
    }
    else if (finishedWith)
    {
        RecordStore_SkipRecord(recordStore, cursor, length);
        advanced = true;
    }
    else if (result == SOLIDSYSLOG_RECORD_STORE_READ_CORRUPT)
    {
        *cursor = blockSize;
        *scanned = SOLIDSYSLOG_RECORD_STORE_SCAN_CORRUPT;
    }
    else
    {
        /* The first unsent record: the scan stops on it. */
    }

    return advanced;
}

/* A sent flag past the end of the data is the last byte of a record a power cut
 * interrupted: the record is damaged, not sent, and no record is read as
 * finished with until its flag has been. */
static inline enum SolidSyslogRecordStoreReadResult RecordStore_IsRecordSentOrDiscarded(
    const struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t recordStart,
    uint16_t length,
    size_t blockSize,
    bool* finishedWith
)
{
    uint8_t flag = SENT_FLAG_UNSENT;
    enum SolidSyslogRecordStoreReadResult result = RecordStore_ReadSpan(
        blockDevice,
        blockIndex,
        RecordStore_SentFlagOffset(recordStore, recordStart, length),
        &flag,
        SENT_FLAG_SIZE,
        blockSize
    );
    *finishedWith = RecordStore_FlagMarksSentOrDiscarded(flag);
    return result;
}

static inline void RecordStore_SkipRecord(
    const struct SolidSyslogRecordStore* recordStore,
    size_t* cursor,
    uint16_t length
)
{
    *cursor += SolidSyslogRecordStore_RecordSize(recordStore, length);
}

static inline enum SolidSyslogRecordStoreScanResult RecordStore_ScanResultOf(
    enum SolidSyslogRecordStoreReadResult result
);

// NOLINTBEGIN(bugprone-easily-swappable-parameters) -- blockIndex, cursor and blockSize are a block, a position in it and a bound; distinct semantics
enum SolidSyslogRecordStoreScanResult SolidSyslogRecordStore_ScanToEnd(
    struct SolidSyslogRecordStore* recordStore,
    struct SolidSyslogBlockDevice* blockDevice,
    size_t blockIndex,
    size_t cursor,
    size_t blockSize
)
{
    size_t position = cursor;
    enum SolidSyslogRecordStoreScanResult scanned = SOLIDSYSLOG_RECORD_STORE_SCAN_CLEAN;

    while ((scanned == SOLIDSYSLOG_RECORD_STORE_SCAN_CLEAN) && (position < blockSize))
    {
        uint16_t length = 0U;
        enum SolidSyslogRecordStoreReadResult result =
            RecordStore_ReadRecordExtent(recordStore, blockDevice, blockIndex, position, blockSize, &length);

        if (result == SOLIDSYSLOG_RECORD_STORE_READ_SUCCEEDED)
        {
            RecordStore_SkipRecord(recordStore, &position, length);
        }
        else
        {
            scanned = RecordStore_ScanResultOf(result);
        }
    }

    return scanned;
}

// NOLINTEND(bugprone-easily-swappable-parameters)

/* What a record that would not read means for the block: a device that failed,
 * or data that is corrupt. */
static inline enum SolidSyslogRecordStoreScanResult RecordStore_ScanResultOf(
    enum SolidSyslogRecordStoreReadResult result
)
{
    return (result == SOLIDSYSLOG_RECORD_STORE_READ_DEVICE_FAILED) ? SOLIDSYSLOG_RECORD_STORE_SCAN_DEVICE_FAILED
                                                                   : SOLIDSYSLOG_RECORD_STORE_SCAN_CORRUPT;
}
