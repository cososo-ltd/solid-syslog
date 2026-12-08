/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

#include "SolidSyslogZephyrNorFlash.h"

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
static bool ZephyrNorFlash_DeviceIsReady(const struct SolidSyslogZephyrNorFlash* self);
static bool ZephyrNorFlash_DeviceIsNorFlash(const struct SolidSyslogZephyrNorFlash* self);
static inline bool ZephyrNorFlash_HasExplicitErase(const struct SolidSyslogZephyrNorFlash* self);
static inline bool ZephyrNorFlash_IsMet(bool requirement, enum SolidSyslogZephyrNorFlashErrors lack);
static bool ZephyrNorFlash_LearnThePages(struct SolidSyslogZephyrNorFlash* self);
static bool ZephyrNorFlash_TakePage(const struct flash_pages_info* page, void* context);
static inline bool ZephyrNorFlash_IsInThePartition(
    const struct SolidSyslogZephyrNorFlash* self,
    const struct flash_pages_info* page
);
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
    self->BlockSize = 0U;
    self->BlockCount = 0U;
    return ZephyrNorFlash_OpenThePartition(self, partitionId) && ZephyrNorFlash_DeviceIsReady(self) &&
           ZephyrNorFlash_DeviceIsNorFlash(self) && ZephyrNorFlash_LearnThePages(self);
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
        SolidSyslog_ErrorWithNativeCode(
            SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY,
            &SolidSyslogZephyrNorFlashErrorSource,
            SOLIDSYSLOG_CAT_BAD_CONFIG,
            (int32_t) SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PARTITION_NOT_OPENED,
            (int32_t) result
        );
    }
    return result == 0;
}

static bool ZephyrNorFlash_DeviceIsReady(const struct SolidSyslogZephyrNorFlash* self)
{
    bool ready = flash_area_device_is_ready(self->Partition);
    if (!ready)
    {
        ZephyrNorFlash_Report(
            SOLIDSYSLOG_NOR_FLASH_IO_FAILED_SEVERITY,
            SOLIDSYSLOG_CAT_NOR_FLASH_IO_FAILED,
            SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_DEVICE_NOT_READY
        );
    }
    return ready;
}

/* What the block device above needs of a flash, asked of the driver. */
static bool ZephyrNorFlash_DeviceIsNorFlash(const struct SolidSyslogZephyrNorFlash* self)
{
    return ZephyrNorFlash_IsMet(
        flash_area_erased_val(self->Partition) == (uint8_t) ZEPHYRNORFLASH_ALL_ONES,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_ERASED_VALUE_NOT_ALL_ONES
    ) && ZephyrNorFlash_IsMet(
        flash_area_align(self->Partition) == (uint32_t) ZEPHYRNORFLASH_ONE_BYTE,
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_WRITE_BLOCK_NOT_ONE_BYTE
    ) && ZephyrNorFlash_IsMet(
        ZephyrNorFlash_HasExplicitErase(self),
        SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_NO_EXPLICIT_ERASE
    );
}

static inline bool ZephyrNorFlash_HasExplicitErase(const struct SolidSyslogZephyrNorFlash* self)
{
    const struct flash_parameters* parameters = flash_get_parameters(flash_area_get_device(self->Partition));
    return (flash_params_get_erase_cap(parameters) & FLASH_ERASE_C_EXPLICIT) != 0;
}

/* Reports what the device or the partition lacks. */
static inline bool ZephyrNorFlash_IsMet(bool requirement, enum SolidSyslogZephyrNorFlashErrors lack)
{
    if (!requirement)
    {
        ZephyrNorFlash_Report(SOLIDSYSLOG_BAD_CONFIG_FATAL_SEVERITY, SOLIDSYSLOG_CAT_BAD_CONFIG, lack);
    }
    return requirement;
}

static bool ZephyrNorFlash_LearnThePages(struct SolidSyslogZephyrNorFlash* self)
{
    flash_page_foreach(flash_area_get_device(self->Partition), ZephyrNorFlash_TakePage, self);
    return true;
}

/* Called with each page of the device in turn. */
static bool ZephyrNorFlash_TakePage(const struct flash_pages_info* page, void* context)
{
    struct SolidSyslogZephyrNorFlash* self = context;
    if (ZephyrNorFlash_IsInThePartition(self, page))
    {
        self->BlockSize = page->size;
        self->BlockCount++;
    }
    return true;
}

static inline bool ZephyrNorFlash_IsInThePartition(
    const struct SolidSyslogZephyrNorFlash* self,
    const struct flash_pages_info* page
)
{
    size_t partitionStart = (size_t) self->Partition->fa_off;
    size_t partitionEnd = partitionStart + self->Partition->fa_size;
    size_t pageStart = (size_t) page->start_offset;
    return (pageStart >= partitionStart) && (pageStart < partitionEnd);
}

void SolidSyslogZephyrNorFlash_Cleanup(struct SolidSyslogNorFlash* base)
{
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
    struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
    int result = flash_area_read(self->Partition, ZephyrNorFlash_OffsetOf(self, blockIndex, offset), buffer, count);
    return ZephyrNorFlash_Succeeded(result, SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_READ_FAILED);
}

/* Zephyr answers zero, or a negative errno, which is reported behind the
 * fault. */
static inline bool ZephyrNorFlash_Succeeded(int result, enum SolidSyslogZephyrNorFlashErrors failure)
{
    if (result != 0)
    {
        SolidSyslog_ErrorWithNativeCode(
            SOLIDSYSLOG_NOR_FLASH_IO_FAILED_SEVERITY,
            &SolidSyslogZephyrNorFlashErrorSource,
            SOLIDSYSLOG_CAT_NOR_FLASH_IO_FAILED,
            (int32_t) failure,
            (int32_t) result
        );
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
    struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
    int result = flash_area_write(self->Partition, ZephyrNorFlash_OffsetOf(self, blockIndex, offset), buffer, count);
    return ZephyrNorFlash_Succeeded(result, SOLIDSYSLOG_ZEPHYR_NOR_FLASH_ERROR_PROGRAM_FAILED);
}

static bool ZephyrNorFlash_Erase(struct SolidSyslogNorFlash* base, size_t blockIndex)
{
    struct SolidSyslogZephyrNorFlash* self = ZephyrNorFlash_SelfFromBase(base);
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
