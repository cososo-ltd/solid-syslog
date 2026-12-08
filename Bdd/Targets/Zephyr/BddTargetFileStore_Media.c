/* The Zephyr target's files on a board with media of its own - see
 * BddTargetFileStore.h.
 *
 * The board has a card, under FAT, and a flash part, under LittleFS. Each has
 * its mount point, and the path `set store-path` gives says which the files
 * are on. Only that one is mounted. */
#include "BddTargetFileStore.h"

#include "BddTargetRtosPipeline.h"
#include "BddTargetStoreSettings.h"
#include "SolidSyslogZephyrFsFile.h"

#include <zephyr/fs/fs.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/fs/littlefs.h>
#include <zephyr/storage/flash_map.h>

#include <ff.h>

#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum
{
    MEDIA = 2,
    PATH_BYTES = 64
};

static inline struct fs_mount_t* Chosen(void);
static inline bool IsUnder(const char* path, const char* mountPoint);
static inline bool RemoveAFile(const struct fs_mount_t* medium, bool* removed);

static const char CARD_DISK[] = "SD";

static FATFS card;
FS_LITTLEFS_DECLARE_DEFAULT_CONFIG(flash);

static struct fs_mount_t media[MEDIA] = {
    {.type = FS_FATFS, .mnt_point = "/SD:", .fs_data = &card},
    {
        .type = FS_LITTLEFS,
        .mnt_point = "/lfs",
        .fs_data = &flash,
        .storage_dev = (void*) PARTITION_ID(bdd_store_files),
    },
};

static struct fs_mount_t* mounted = NULL;

/* The card is started whichever medium is used: until its first command it
 * takes the bus's data line for its own, whatever its chip select is doing. */
void BddTargetFileStore_StartMedia(void)
{
    (void) disk_access_ioctl(CARD_DISK, DISK_IOCTL_CTRL_INIT, NULL);
}

/* Zephyr formats a medium when the mount finds no filesystem on it. */
bool BddTargetFileStore_Mount(void)
{
    if (mounted == NULL)
    {
        struct fs_mount_t* medium = Chosen();
        int result = (medium != NULL) ? fs_mount(medium) : -ENOENT;
        if (result != 0)
        {
            (void) printf("[solidsyslog] store mount failed: errno=%d\n", -result);
        }
        else
        {
            mounted = medium;
        }
    }
    return mounted != NULL;
}

static inline struct fs_mount_t* Chosen(void)
{
    const char* path = BddTargetStoreSettings_PathPrefix(BDD_TARGET_STORE_PATH_PREFIX);
    struct fs_mount_t* chosen = NULL;
    for (size_t index = 0U; index < (size_t) MEDIA; index++)
    {
        if (IsUnder(path, media[index].mnt_point))
        {
            chosen = &media[index];
        }
    }
    return chosen;
}

static inline bool IsUnder(const char* path, const char* mountPoint)
{
    size_t length = strlen(mountPoint);
    return (strncmp(path, mountPoint, length) == 0) && (path[length] == '/');
}

void BddTargetFileStore_Unmount(void)
{
    if (mounted != NULL)
    {
        (void) fs_unmount(mounted);
        mounted = NULL;
    }
}

struct SolidSyslogFile* BddTargetFileStore_CreateFile(void)
{
    return SolidSyslogZephyrFsFile_Create();
}

void BddTargetFileStore_DestroyFile(struct SolidSyslogFile* file)
{
    SolidSyslogZephyrFsFile_Destroy(file);
}

/* Removes every file at the top of the chosen medium, which holds nothing but
 * the store's. */
bool BddTargetFileStore_Wipe(void)
{
    bool ok = BddTargetFileStore_Mount();
    bool removed = ok;
    while (ok && removed)
    {
        ok = RemoveAFile(mounted, &removed);
    }
    BddTargetFileStore_Unmount();
    return ok;
}

/* The directory is opened afresh for each file, so that no removal happens
 * under an open directory. */
static inline bool RemoveAFile(const struct fs_mount_t* medium, bool* removed)
{
    struct fs_dir_t directory;
    struct fs_dirent entry = {0};
    char path[PATH_BYTES] = {0};
    fs_dir_t_init(&directory);
    bool ok = fs_opendir(&directory, medium->mnt_point) == 0;
    bool more = ok;
    bool found = false;
    while (more && !found)
    {
        ok = fs_readdir(&directory, &entry) == 0;
        more = ok && (entry.name[0] != '\0');
        found = more && (entry.type == FS_DIR_ENTRY_FILE);
    }
    if (directory.mp != NULL)
    {
        (void) fs_closedir(&directory);
    }
    *removed = false;
    if (found)
    {
        int formatted = snprintf(path, sizeof(path), "%s/%s", medium->mnt_point, entry.name);
        ok = (formatted > 0) && ((size_t) formatted < sizeof(path)) && (fs_unlink(path) == 0);
        *removed = ok;
    }
    return ok;
}
