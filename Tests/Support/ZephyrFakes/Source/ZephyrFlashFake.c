#include "ZephyrFlashFake.h"

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/storage/flash_map.h>

enum
{
    FLASH_FAKE_ERASED = 0xFF,
    FLASH_FAKE_PAGES = ZEPHYR_FLASH_FAKE_DEVICE_BYTES / ZEPHYR_FLASH_FAKE_PAGE_BYTES
};

static const struct device flashFakeDevice = {"flash-fake"};
static struct flash_area flashFakeArea;
static struct flash_parameters flashFakeParameters;
static uint8_t flashFakeBytes[ZEPHYR_FLASH_FAKE_DEVICE_BYTES];
static size_t flashFakePageSizes[ZEPHYR_FLASH_FAKE_DEVICE_BYTES / ZEPHYR_FLASH_FAKE_PAGE_BYTES];
static bool flashFakeDeviceReady;
static unsigned flashFakeOpenCount;
static unsigned flashFakeCloseCount;
static int flashFakeOpenResult;
static unsigned flashFakeReadCount;
static int flashFakeReadResult;
static unsigned flashFakeWriteCount;
static int flashFakeWriteResult;
static unsigned flashFakeEraseCount;
static size_t flashFakeEraseOffset;
static size_t flashFakeEraseSize;
static int flashFakeEraseResult;

static bool IsWithinPartition(off_t off, size_t len);

void ZephyrFlashFake_Reset(void)
{
    flashFakeArea.fa_id = ZEPHYR_FLASH_FAKE_PARTITION_ID;
    flashFakeArea.pad16 = 0;
    flashFakeArea.fa_off = ZEPHYR_FLASH_FAKE_PARTITION_OFFSET;
    flashFakeArea.fa_size = ZEPHYR_FLASH_FAKE_PARTITION_BYTES;
    flashFakeArea.fa_dev = &flashFakeDevice;
    flashFakeParameters.write_block_size = 1;
    flashFakeParameters.caps.no_explicit_erase = false;
    flashFakeParameters.caps.erase_value_readback_unsupported = false;
    flashFakeParameters.erase_value = FLASH_FAKE_ERASED;
    memset(flashFakeBytes, FLASH_FAKE_ERASED, sizeof(flashFakeBytes));
    ZephyrFlashFake_SetPageSizeFrom(0, ZEPHYR_FLASH_FAKE_PAGE_BYTES);
    flashFakeDeviceReady = true;
    flashFakeOpenCount = 0;
    flashFakeCloseCount = 0;
    flashFakeOpenResult = 0;
    flashFakeReadCount = 0;
    flashFakeReadResult = 0;
    flashFakeWriteCount = 0;
    flashFakeWriteResult = 0;
    flashFakeEraseCount = 0;
    flashFakeEraseOffset = 0;
    flashFakeEraseSize = 0;
    flashFakeEraseResult = 0;
}

uint8_t* ZephyrFlashFake_DeviceBytes(void)
{
    return flashFakeBytes;
}

void ZephyrFlashFake_SetPartition(size_t offset, size_t size)
{
    flashFakeArea.fa_off = (off_t) offset;
    flashFakeArea.fa_size = size;
}

void ZephyrFlashFake_SetPageSize(size_t pageIndex, size_t size)
{
    flashFakePageSizes[pageIndex] = size;
}

void ZephyrFlashFake_SetPageSizeFrom(size_t pageIndex, size_t size)
{
    for (size_t index = pageIndex; index < (size_t) FLASH_FAKE_PAGES; index++)
    {
        flashFakePageSizes[index] = size;
    }
}

void ZephyrFlashFake_SetDeviceReady(bool ready)
{
    flashFakeDeviceReady = ready;
}

void ZephyrFlashFake_SetErasedValue(uint8_t value)
{
    flashFakeParameters.erase_value = value;
}

void ZephyrFlashFake_SetErasedValueReadable(bool isReadable)
{
    flashFakeParameters.caps.erase_value_readback_unsupported = !isReadable;
}

void ZephyrFlashFake_SetWriteBlockSize(size_t size)
{
    flashFakeParameters.write_block_size = size;
}

void ZephyrFlashFake_SetExplicitErase(bool isExplicit)
{
    flashFakeParameters.caps.no_explicit_erase = !isExplicit;
}

unsigned ZephyrFlashFake_OpenCallCount(void)
{
    return flashFakeOpenCount;
}

unsigned ZephyrFlashFake_CloseCallCount(void)
{
    return flashFakeCloseCount;
}

void ZephyrFlashFake_SetOpenResult(int result)
{
    flashFakeOpenResult = result;
}

unsigned ZephyrFlashFake_ReadCallCount(void)
{
    return flashFakeReadCount;
}

void ZephyrFlashFake_SetReadResult(int result)
{
    flashFakeReadResult = result;
}

unsigned ZephyrFlashFake_WriteCallCount(void)
{
    return flashFakeWriteCount;
}

void ZephyrFlashFake_SetWriteResult(int result)
{
    flashFakeWriteResult = result;
}

unsigned ZephyrFlashFake_EraseCallCount(void)
{
    return flashFakeEraseCount;
}

size_t ZephyrFlashFake_LastEraseOffset(void)
{
    return flashFakeEraseOffset;
}

size_t ZephyrFlashFake_LastEraseSize(void)
{
    return flashFakeEraseSize;
}

void ZephyrFlashFake_SetEraseResult(int result)
{
    flashFakeEraseResult = result;
}

const struct flash_parameters* flash_get_parameters(const struct device* dev)
{
    (void) dev;
    return &flashFakeParameters;
}

int flash_params_get_erase_cap(const struct flash_parameters* p)
{
    return p->caps.no_explicit_erase ? 0 : FLASH_ERASE_C_EXPLICIT;
}

/* The page the offset is in. Past the last page Zephyr answers -EINVAL and
 * leaves the end of the device behind in info, and so does this. */
bool flash_params_erase_value_readable(const struct flash_parameters* p)
{
    return !p->caps.erase_value_readback_unsupported;
}

int flash_get_page_info_by_offs(const struct device* dev, off_t offset, struct flash_pages_info* info)
{
    (void) dev;
    int result = -EINVAL;
    info->start_offset = 0;
    info->size = 0U;
    info->index = 0U;
    while ((result != 0) && (info->index < (uint32_t) FLASH_FAKE_PAGES) &&
           ((size_t) info->start_offset < sizeof(flashFakeBytes)))
    {
        info->size = flashFakePageSizes[info->index];
        if (offset < (info->start_offset + (off_t) info->size))
        {
            result = 0;
        }
        else
        {
            info->start_offset += (off_t) info->size;
            info->index++;
        }
    }
    return result;
}

int flash_area_open(uint8_t id, const struct flash_area** fa)
{
    flashFakeOpenCount++;
    int result = flashFakeOpenResult;
    if ((result == 0) && (id != (uint8_t) ZEPHYR_FLASH_FAKE_PARTITION_ID))
    {
        result = -ENOENT;
    }
    if ((result == 0) && !flashFakeDeviceReady)
    {
        result = -ENODEV;
    }
    if (result == 0)
    {
        *fa = &flashFakeArea;
    }
    return result;
}

void flash_area_close(const struct flash_area* fa)
{
    (void) fa;
    flashFakeCloseCount++;
}

int flash_area_read(const struct flash_area* fa, off_t off, void* dst, size_t len)
{
    flashFakeReadCount++;
    int result = flashFakeReadResult;
    if ((result == 0) && !IsWithinPartition(off, len))
    {
        result = -EINVAL;
    }
    if (result == 0)
    {
        memcpy(dst, &flashFakeBytes[fa->fa_off + off], len);
    }
    return result;
}

static bool IsWithinPartition(off_t off, size_t len)
{
    return (off >= 0) && ((size_t) off < flashFakeArea.fa_size) && (len <= (flashFakeArea.fa_size - (size_t) off));
}

int flash_area_write(const struct flash_area* fa, off_t off, const void* src, size_t len)
{
    flashFakeWriteCount++;
    int result = flashFakeWriteResult;
    if ((result == 0) && !IsWithinPartition(off, len))
    {
        result = -EINVAL;
    }
    if (result == 0)
    {
        const uint8_t* bytes = src;
        for (size_t index = 0; index < len; index++)
        {
            flashFakeBytes[(size_t) (fa->fa_off + off) + index] &= bytes[index];
        }
    }
    return result;
}

int flash_area_erase(const struct flash_area* fa, off_t off, size_t len)
{
    flashFakeEraseCount++;
    flashFakeEraseOffset = (size_t) off;
    flashFakeEraseSize = len;
    int result = flashFakeEraseResult;
    if ((result == 0) && !IsWithinPartition(off, len))
    {
        result = -EINVAL;
    }
    if (result == 0)
    {
        memset(&flashFakeBytes[fa->fa_off + off], FLASH_FAKE_ERASED, len);
    }
    return result;
}

uint32_t flash_area_align(const struct flash_area* fa)
{
    (void) fa;
    return (uint32_t) flashFakeParameters.write_block_size;
}

uint8_t flash_area_erased_val(const struct flash_area* fa)
{
    (void) fa;
    return flashFakeParameters.erase_value;
}

const struct device* flash_area_get_device(const struct flash_area* fa)
{
    return fa->fa_dev;
}
