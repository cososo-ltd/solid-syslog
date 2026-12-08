#ifndef BDD_TARGET_FILE_STORE_H
#define BDD_TARGET_FILE_STORE_H

#include <stdbool.h>

struct SolidSyslogFile;

/* Where the Zephyr target keeps a store that is in files - see
 * BddTargetStore.h. The files are on a filesystem Zephyr mounts over one of
 * the board's media, which the board's own file of these functions knows. */

/* What a board must do to its media before any of them is used, whichever the
 * store is on. */
void BddTargetFileStore_StartMedia(void);
/* Mounts, formatting a medium that holds no filesystem. Answers true at once
 * when it is already mounted. */
bool BddTargetFileStore_Mount(void);
void BddTargetFileStore_Unmount(void);
struct SolidSyslogFile* BddTargetFileStore_CreateFile(void);
void BddTargetFileStore_DestroyFile(struct SolidSyslogFile* file);
/* Leaves the medium holding no store. Answers false where the harness
 * replaces the medium instead. */
bool BddTargetFileStore_Wipe(void);

#endif /* BDD_TARGET_FILE_STORE_H */
