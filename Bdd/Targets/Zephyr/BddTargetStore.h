#ifndef BDD_TARGET_STORE_H
#define BDD_TARGET_STORE_H

#include <stdbool.h>

struct SolidSyslogBlockDevice;

/* The Zephyr target behind the pipeline's store seam - see
 * BddTargetRtosPipeline.h. The path `set store-path` gives says where the
 * store is kept: under BDD_TARGET_STORE_FLASH_PATH it is directly on a
 * partition of a NOR flash, with no filesystem, and anywhere else it is in
 * files (BddTargetFileStore.h). */
#define BDD_TARGET_STORE_FLASH_PATH "/raw"

bool BddTargetStore_Mount(void);
void BddTargetStore_Unmount(void);
struct SolidSyslogBlockDevice* BddTargetStore_CreateBlockDevice(void);
void BddTargetStore_DestroyBlockDevice(struct SolidSyslogBlockDevice* device);
bool BddTargetStore_Wipe(void);

#endif /* BDD_TARGET_STORE_H */
