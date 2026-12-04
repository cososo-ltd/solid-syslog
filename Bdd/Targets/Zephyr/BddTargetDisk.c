/* The semihosted disk - see BddTargetDisk.h.
 *
 * Behave removes the file around each scenario, so each one starts with no
 * filesystem. */
#include "BddTargetDisk.h"

#include <zephyr/arch/common/semihost.h>
#include <zephyr/drivers/disk.h>

#include <errno.h>
#include <stdint.h>

enum
{
    SECTOR_BYTES = 512,
    SECTOR_COUNT = 16384,
    /* A file has no erase block, so a sector stands for one. */
    SECTORS_PER_ERASE_BLOCK = 1,
    DISK_BYTES = SECTOR_COUNT * SECTOR_BYTES
};

static const char IMAGE_PATH[] = "solidsyslog-disk.img";

static long image = -1;

static int Init(struct disk_info* disk);
static int Status(struct disk_info* disk);
static int Read(struct disk_info* disk, uint8_t* buffer, uint32_t sector, uint32_t count);
static int Write(struct disk_info* disk, const uint8_t* buffer, uint32_t sector, uint32_t count);
static int Ioctl(struct disk_info* disk, uint8_t command, void* buffer);

static long OpenImage(void);
static long OpenExistingImage(void);
static long CreateImage(void);
static inline bool IsRangeValid(uint32_t sector, uint32_t count);

static const struct disk_operations OPERATIONS = {
    .init = Init,
    .status = Status,
    .read = Read,
    .write = Write,
    .ioctl = Ioctl,
};

static struct disk_info diskInfo = {
    .name = BDD_TARGET_DISK_NAME,
    .ops = &OPERATIONS,
};

static bool registered = false;

bool BddTargetDisk_EnsureRegistered(void)
{
    if (!registered)
    {
        image = OpenImage();
        registered = (image >= 0) && (disk_access_register(&diskInfo) == 0);
    }
    return registered;
}

static long OpenImage(void)
{
    long handle = OpenExistingImage();
    if (handle < 0)
    {
        handle = CreateImage();
    }
    return handle;
}

/* A file shorter than the disk is one an earlier run was stopped while
 * making, and is not opened. */
static long OpenExistingImage(void)
{
    long handle = semihost_open(IMAGE_PATH, SEMIHOST_OPEN_RB_PLUS);
    if ((handle >= 0) && (semihost_flen(handle) < (long) DISK_BYTES))
    {
        (void) semihost_close(handle);
        handle = -1;
    }
    return handle;
}

/* Creates or truncates, then extends by writing one zero as the last byte.
 * The host leaves the rest a hole, which reads as zeros. */
static long CreateImage(void)
{
    static const uint8_t ZERO_BYTE = 0U;
    long handle = semihost_open(IMAGE_PATH, SEMIHOST_OPEN_WB_PLUS);
    if ((handle >= 0) &&
        ((semihost_seek(handle, (long) DISK_BYTES - 1) != 0) || (semihost_write(handle, &ZERO_BYTE, 1) != 0)))
    {
        (void) semihost_close(handle);
        handle = -1;
    }
    return handle;
}

static int Init(struct disk_info* disk)
{
    (void) disk;
    return 0;
}

static int Status(struct disk_info* disk)
{
    (void) disk;
    return DISK_STATUS_OK;
}

static int Read(struct disk_info* disk, uint8_t* buffer, uint32_t sector, uint32_t count)
{
    (void) disk;
    int result = -EINVAL;
    if (IsRangeValid(sector, count))
    {
        long bytes = (long) count * (long) SECTOR_BYTES;
        bool done = (semihost_seek(image, (long) sector * (long) SECTOR_BYTES) == 0) &&
                    (semihost_read(image, buffer, bytes) == bytes);
        result = done ? 0 : -EIO;
    }
    return result;
}

static int Write(struct disk_info* disk, const uint8_t* buffer, uint32_t sector, uint32_t count)
{
    (void) disk;
    int result = -EINVAL;
    if (IsRangeValid(sector, count))
    {
        long bytes = (long) count * (long) SECTOR_BYTES;
        bool done = (semihost_seek(image, (long) sector * (long) SECTOR_BYTES) == 0) &&
                    (semihost_write(image, buffer, bytes) == 0);
        result = done ? 0 : -EIO;
    }
    return result;
}

/* The subtraction keeps sector + count from wrapping. */
static inline bool IsRangeValid(uint32_t sector, uint32_t count)
{
    return (count <= (uint32_t) SECTOR_COUNT) && (sector <= ((uint32_t) SECTOR_COUNT - count));
}

/* A write returns with its sectors in the file, so a sync has nothing to do. */
static int Ioctl(struct disk_info* disk, uint8_t command, void* buffer)
{
    (void) disk;
    int result = 0;
    switch (command)
    {
        case DISK_IOCTL_GET_SECTOR_COUNT:
            *(uint32_t*) buffer = (uint32_t) SECTOR_COUNT;
            break;
        case DISK_IOCTL_GET_SECTOR_SIZE:
            *(uint32_t*) buffer = (uint32_t) SECTOR_BYTES;
            break;
        case DISK_IOCTL_GET_ERASE_BLOCK_SZ:
            *(uint32_t*) buffer = (uint32_t) SECTORS_PER_ERASE_BLOCK;
            break;
        case DISK_IOCTL_CTRL_SYNC:
        case DISK_IOCTL_CTRL_INIT:
        case DISK_IOCTL_CTRL_DEINIT:
            break;
        default:
            result = -EINVAL;
            break;
    }
    return result;
}
