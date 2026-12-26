/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrNorFlash.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "SolidSyslogError.h"
#include "SolidSyslogErrorCategory.h"
#include "SolidSyslogNorFlashCategories.h"
#include "SolidSyslogNorFlashDefinition.h"
#include "SolidSyslogNullNorFlash.h"
#include "SolidSyslogZephyrNorFlashErrors.h"
#include "SolidSyslogZephyrNorFlashPrivate.h"

#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>

const struct SolidSyslogErrorSource SolidSyslogZephyrNorFlashErrorSource = {
    "ZephyrNorFlash",
    SolidSyslogZephyrNorFlashErrors_Name
};

enum
{
    ZEPHYRNORFLASH_ALL_ONES = 0xFF,
    ZEPHYRNORFLASH_ONE_BYTE = 1
};

static bool ZephyrNorFlash_Read(
    struct SolidSyslogNorFlash* base,
    size_t blockIndex,
    size_t offset,
    void* buffer,
    size_t count
);
static bool ZephyrNorFlash_Program(
    struct SolidSyslogNorFlash* base,
    size_t blockIndex,
    size_t offset,
    const void* buffer,
    size_t count
);
static bool ZephyrNorFlash_Erase(struct SolidSyslogNorFlash* base, size_t blockIndex);
static size_t ZephyrNorFlash_GetBlockSize(struct SolidSyslogNorFlash* base);
static size_t ZephyrNorFlash_GetBlockCount(struct SolidSyslogNorFlash* base);

static inline struct SolidSyslogZephyrNorFlash* ZephyrNorFlash_SelfFromBase(struct SolidSyslogNorFlash* base);
static bool ZephyrNorFlash_OpenThePartition(struct SolidSyslogZephyrNorFlash* self, uint8_t partitionId);
static inline void ZephyrNorFlash_ReportNotOpened(int result);
static inline void ZephyrNorFlash_ReportIoFailure(enum SolidSyslogZephyrNorFlashErrors failure, int result);
static bool ZephyrNorFlash_DeviceIsNorFlash(const struct SolidSyslogZephyrNorFlash* self);
static inline bool ZephyrNorFlash_ErasedBytesReadAsAllOnes(const struct SolidSyslogZephyrNorFlash* self);
static inline bool ZephyrNorFlash_HasExplicitErase(const struct SolidSyslogZephyrNorFlash* self);
static inline bool ZephyrNorFlash_RequirementIsMet(bool requirement, enum SolidSyslogZephyrNorFlashErrors lack);
static bool ZephyrNorFlash_LearnThePages(struct SolidSyslogZephyrNorFlash* self);
static inline bool ZephyrNorFlash_Succeeded(int result, enum SolidSyslogZephyrNorFlashErrors failure);
static inline off_t ZephyrNorFlash_OffsetOf(
    const struct SolidSyslogZephyrNorFlash* self,
    size_t blockIndex,
    size_t offset
);

bool SolidSyslogZephyrNorFlash_Initialise(struct SolidSyslogNorFlash* base, uint8_t partitionId)
{
    struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
    self->Base = *SolidSyslogNullNorFlash_Get();
    self->Base.Read = ZephyrNorFlash_Read;
    self->Base.Program = ZephyrNorFlash_Program;
    self->Base.Erase = ZephyrNorFlash_Erase;
    self->Base.GetBlockSize = ZephyrNorFlash_GetBlockSize;
    self->Base.GetBlockCount = ZephyrNorFlash_GetBlockCount;
    self->Partition = NULL;
    return ZephyrNorFlash_OpenThePartition(self, partitionId) && ZephyrNorFlash_DeviceIsNorFlash(self) &&
           ZephyrNorFlash_LearnThePages(self);
}

static inline struct SolidSyslogZephyrNorFlash* ZephyrNorFlash_SelfFromBase(struct SolidSyslogNorFlash* base)
{
    return (struct SolidSyslogZephyrNorFlash*) base;
}

static bool ZephyrNorFlash_OpenThePartition(struct SolidSyslogZephyrNorFlash* self, uint8_t partitionId)
{
    int result = flash_area_open(partitionId, &self->Partition);
    if (result != 0)
    {
        ZephyrNorFlash_ReportNotOpened(result);
    }
    return result == 0;
}

/* Zephyr opens no partition of a device that is not ready, and answers
 * -ENODEV. That is a fault of the hardware, where any other is a fault of what
 * Create was given. */
static inline void ZephyrNorFlash_ReportNotOpened(int result)
{
    if (result == -ENODEV)
    {
        ZephyrNorFlash_ReportIoFailure(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_DEVICE_NOT_READY, result);
    }
    else
    {
        SolidSyslog_ErrorWithNativeCode(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            &SolidSyslogZephyrNorFlashErrorSource,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            (int32_t) SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_OPENED,
            (int32_t) result
        );
    }
}

/* With the negative errno Zephyr answered behind the fault. */
static inline void ZephyrNorFlash_ReportIoFailure(enum SolidSyslogZephyrNorFlashErrors failure, int result)
{
    SolidSyslog_ErrorWithNativeCode(
        SOLIDSYSLOG_NOR_FLASH_IO_FAILED_SEVERITY,
        &SolidSyslogZephyrNorFlashErrorSource,
        SOLIDSYSLOG_CAT_NOR_FLASH_IO_FAILED,
        (int32_t) failure,
        (int32_t) result
    );
}

/* What the block device above needs of a flash, asked of the driver. */
static bool ZephyrNorFlash_DeviceIsNorFlash(const struct SolidSyslogZephyrNorFlash* self)
{
    return ZephyrNorFlash_RequirementIsMet(
               ZephyrNorFlash_ErasedBytesReadAsAllOnes(self),
               SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASED_VALUE_NOT_ALL_ONES
           ) &&
           ZephyrNorFlash_RequirementIsMet(
               flash_area_align(self->Partition) == (uint32_t) ZEPHYRNORFLASH_ONE_BYTE,
               SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_WRITE_BLOCK_NOT_ONE_BYTE
           ) &&
           ZephyrNorFlash_RequirementIsMet(
               ZephyrNorFlash_HasExplicitErase(self),
               SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_NO_EXPLICIT_ERASE
           );
}

static inline bool ZephyrNorFlash_ErasedBytesReadAsAllOnes(const struct SolidSyslogZephyrNorFlash* self)
{
    const struct flash_parameters* parameters = flash_get_parameters(flash_area_get_device(self->Partition));
    return (flash_area_erased_val(self->Partition) == (uint8_t) ZEPHYRNORFLASH_ALL_ONES) &&
           SolidSyslogZephyrNorFlash_ErasedBytesReadBack(parameters);
}

static inline bool ZephyrNorFlash_HasExplicitErase(const struct SolidSyslogZephyrNorFlash* self)
{
    const struct flash_parameters* parameters = flash_get_parameters(flash_area_get_device(self->Partition));
    uint32_t capabilities = (uint32_t) flash_params_get_erase_cap(parameters);
    return (capabilities & (uint32_t) FLASH_ERASE_C_EXPLICIT) != 0U;
}

/* Reports what the device or the partition lacks. */
static inline bool ZephyrNorFlash_RequirementIsMet(bool requirement, enum SolidSyslogZephyrNorFlashErrors lack)
{
    if (!requirement)
    {
        ZephyrNorFlash_Report(SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY, SOLIDSYSLOG_CAT_BAD_CONFIG, lack);
    }
    return requirement;
}

/* A block is a page of the driver's layout, so the partition must be whole
 * pages of it. The walk stops at a page that does not start where the last
 * ended, which is one the partition begins part way into, and at an offset the
 * device has no page for. */
static bool ZephyrNorFlash_LearnThePages(struct SolidSyslogZephyrNorFlash* self)
{
    const struct device* device = flash_area_get_device(self->Partition);
    size_t end = (size_t) self->Partition->fa_off + self->Partition->fa_size;
    size_t next = (size_t) self->Partition->fa_off;
    size_t first = 0U;
    size_t count = 0U;
    bool isWalking = true;
    bool isAlike = true;
    while (isWalking && (next < end))
    {
        struct flash_pages_info page = {0, 0U, 0U};
        isWalking =
            (flash_get_page_info_by_offs(device, (off_t) next, &page) == 0) && ((size_t) page.start_offset == next);
        if (isWalking)
        {
            first = (count == 0U) ? page.size : first;
            isAlike = isAlike && (page.size == first);
            count++;
            next += page.size;
        }
    }
    self->BlockSize = first;
    self->BlockCount = count;
    return ZephyrNorFlash_RequirementIsMet(next == end, SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_WHOLE_PAGES) &&
           ZephyrNorFlash_RequirementIsMet(isAlike, SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PAGES_DIFFER);
}

void SolidSyslogZephyrNorFlash_Cleanup(struct SolidSyslogNorFlash* base)
{
    const struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
    if (self->Partition != NULL)
    {
        flash_area_close(self->Partition);
    }
    *base = *SolidSyslogNullNorFlash_Get();
}

static bool ZephyrNorFlash_Read(
    struct SolidSyslogNorFlash* base,
    size_t blockIndex,
    size_t offset,
    void* buffer,
    size_t count
)
{
    const struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
    int result = flash_area_read(self->Partition, ZephyrNorFlash_OffsetOf(self, blockIndex, offset), buffer, count);
    return ZephyrNorFlash_Succeeded(result, SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_READ_FAILED);
}

/* Zephyr answers zero, or a negative errno. */
static inline bool ZephyrNorFlash_Succeeded(int result, enum SolidSyslogZephyrNorFlashErrors failure)
{
    if (result != 0)
    {
        ZephyrNorFlash_ReportIoFailure(failure, result);
    }
    return result == 0;
}

/* Where in the partition a byte of a block is. */
static inline off_t ZephyrNorFlash_OffsetOf(
    const struct SolidSyslogZephyrNorFlash* self,
    size_t blockIndex,
    size_t offset
)
{
    return (off_t) ((blockIndex * self->BlockSize) + offset);
}

static bool ZephyrNorFlash_Program(
    struct SolidSyslogNorFlash* base,
    size_t blockIndex,
    size_t offset,
    const void* buffer,
    size_t count
)
{
    const struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
    int result = flash_area_write(self->Partition, ZephyrNorFlash_OffsetOf(self, blockIndex, offset), buffer, count);
    return ZephyrNorFlash_Succeeded(result, SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PROGRAM_FAILED);
}

static bool ZephyrNorFlash_Erase(struct SolidSyslogNorFlash* base, size_t blockIndex)
{
    const struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
    int result = flash_area_erase(self->Partition, ZephyrNorFlash_OffsetOf(self, blockIndex, 0U), self->BlockSize);
    return ZephyrNorFlash_Succeeded(result, SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASE_FAILED);
}

static size_t ZephyrNorFlash_GetBlockSize(struct SolidSyslogNorFlash* base)
{
    return ZephyrNorFlash_SelfFromBase(base)->BlockSize;
}

static size_t ZephyrNorFlash_GetBlockCount(struct SolidSyslogNorFlash* base)
{
    return ZephyrNorFlash_SelfFromBase(base)->BlockCount;
}
