/* The volume of a store in files, on native_sim: LittleFS on a partition of
 * the board's simulated flash.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerVolume.h"

#include <zephyr/fs/fs.h>
#include <zephyr/fs/littlefs.h>
#include <zephyr/storage/flash_map.h>

#include <stdio.h>

FS_LITTLEFS_DECLARE_DEFAULT_CONFIG(filesystem);

static struct fs_mount_t mount = {
    .type = FS_LITTLEFS,
    .mnt_point = "/lfs",
    .fs_data = &filesystem,
    .storage_dev = (void*) PARTITION_ID(bdd_store),
};

/* Zephyr formats the partition when the mount finds no filesystem on it. The
 * harness removes the flash's file between scenarios, so that is the usual
 * path. */
void BddTargetLoggerVolume_Mount(void)
{
    int result = fs_mount(&mount);
    if (result != 0)
    {
        (void) printf("[solidsyslog] littlefs mount failed: errno=%d\n", -result);
    }
}
