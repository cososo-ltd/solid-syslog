/* The Zephyr target's store - see BddTargetStore.h. */
#include "BddTargetStore.h"

#include "BddTargetFileStore.h"
#include "BddTargetNorFlashStore.h"
#include "BddTargetRtosPipeline.h"
#include "BddTargetStoreSettings.h"
#include "SolidSyslogFileBlockDevice.h"

#include <stddef.h>
#include <string.h>

static inline bool PathIsOnTheFlash(void);

/* Which of the two the last Mount took, and the last block device is over. */
static bool mountedOnTheFlash = false;
static bool deviceIsOnTheFlash = false;
static struct SolidSyslogFile* file = NULL;

bool BddTargetStore_Mount(void)
{
    BddTargetFileStore_StartMedia();
    mountedOnTheFlash = PathIsOnTheFlash();
    return mountedOnTheFlash ? BddTargetNorFlashStore_Mount() : BddTargetFileStore_Mount();
}

static inline bool PathIsOnTheFlash(void)
{
    static const char FLASH_PATH[] = BDD_TARGET_STORE_FLASH_PATH "/";
    const char* path = BddTargetStoreSettings_PathPrefix(BDD_TARGET_STORE_PATH_PREFIX);
    return strncmp(path, FLASH_PATH, sizeof(FLASH_PATH) - 1U) == 0;
}

/* Each is safe to call with nothing of its own mounted. */
void BddTargetStore_Unmount(void)
{
    BddTargetNorFlashStore_Unmount();
    BddTargetFileStore_Unmount();
}

struct SolidSyslogBlockDevice* BddTargetStore_CreateBlockDevice(void)
{
    struct SolidSyslogBlockDevice* device = NULL;
    deviceIsOnTheFlash = mountedOnTheFlash;
    if (deviceIsOnTheFlash)
    {
        device = BddTargetNorFlashStore_CreateBlockDevice();
    }
    else
    {
        file = BddTargetFileStore_CreateFile();
        device = SolidSyslogFileBlockDevice_Create(
            file,
            BddTargetStoreSettings_PathPrefix(BDD_TARGET_STORE_PATH_PREFIX),
            BddTargetStoreSettings_MaxBlockSize()
        );
    }
    return device;
}

void BddTargetStore_DestroyBlockDevice(struct SolidSyslogBlockDevice* device)
{
    if (deviceIsOnTheFlash)
    {
        BddTargetNorFlashStore_DestroyBlockDevice(device);
    }
    else
    {
        SolidSyslogFileBlockDevice_Destroy(device);
        BddTargetFileStore_DestroyFile(file);
        file = NULL;
    }
}

bool BddTargetStore_Wipe(void)
{
    BddTargetFileStore_StartMedia();
    return PathIsOnTheFlash() ? BddTargetNorFlashStore_Wipe() : BddTargetFileStore_Wipe();
}
