#ifndef BDD_TARGET_STORE_H
#define BDD_TARGET_STORE_H

#include <stdbool.h>

struct SolidSyslogFile;

/* The Zephyr target behind the pipeline's store seam - see
 * BddTargetRtosPipeline.h. The store's files are on LittleFS, which Zephyr
 * mounts at BDD_TARGET_STORE_MOUNT_POINT over the target's disk. */
#define BDD_TARGET_STORE_MOUNT_POINT "/lfs"

/* Mounts, formatting a disk that holds no filesystem. Answers true at once
 * when it is already mounted. */
bool BddTargetStore_Mount(void);
void BddTargetStore_Unmount(void);
struct SolidSyslogFile* BddTargetStore_CreateFile(void);
void BddTargetStore_DestroyFile(struct SolidSyslogFile* file);
/* Answers false: the harness replaces the disk. */
bool BddTargetStore_Wipe(void);

#endif /* BDD_TARGET_STORE_H */
