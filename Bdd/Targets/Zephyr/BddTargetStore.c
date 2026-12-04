/* The Zephyr target's store - see BddTargetStore.h. */
#include "BddTargetStore.h"

#include "BddTargetDisk.h"
#include "SolidSyslogZephyrFsFile.h"

#include <zephyr/fs/fs.h>
#include <zephyr/fs/littlefs.h>

#include <errno.h>
#include <stdio.h>

FS_LITTLEFS_DECLARE_DEFAULT_CONFIG(filesystem);

static struct fs_mount_t mount = {
    .type = FS_LITTLEFS,
    .mnt_point = BDD_TARGET_STORE_MOUNT_POINT,
    .fs_data = &filesystem,
    .storage_dev = (void*) BDD_TARGET_DISK_NAME,
    .flags = FS_MOUNT_FLAG_USE_DISK_ACCESS,
};

static bool mounted = false;

/* Zephyr formats the disk when the mount finds no filesystem on it. Behave
 * removes the disk between scenarios, so that is the usual path. */
bool BddTargetStore_Mount(void)
{
    if (!mounted)
    {
        int result = BddTargetDisk_EnsureRegistered() ? fs_mount(&mount) : -ENODEV;
        if (result != 0)
        {
            (void) printf("[solidsyslog] littlefs mount failed: errno=%d\n", -result);
        }
        mounted = (result == 0);
    }
    return mounted;
}

void BddTargetStore_Unmount(void)
{
    if (mounted)
    {
        (void) fs_unmount(&mount);
        mounted = false;
    }
}

struct SolidSyslogFile* BddTargetStore_CreateFile(void)
{
    return SolidSyslogZephyrFsFile_Create();
}

void BddTargetStore_DestroyFile(struct SolidSyslogFile* file)
{
    SolidSyslogZephyrFsFile_Destroy(file);
}

bool BddTargetStore_Wipe(void)
{
    return false;
}
