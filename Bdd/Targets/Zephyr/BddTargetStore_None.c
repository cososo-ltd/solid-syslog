/* The Zephyr target's store on a board that has no medium for one - see
 * BddTargetStore.h. The mount fails, so `set store file` is refused and the
 * target stays on the store it started with. */
#include "BddTargetStore.h"

#include <stddef.h>

bool BddTargetStore_Mount(void)
{
    return false;
}

void BddTargetStore_Unmount(void)
{
}

struct SolidSyslogFile* BddTargetStore_CreateFile(void)
{
    return NULL;
}

void BddTargetStore_DestroyFile(struct SolidSyslogFile* file)
{
    (void) file;
}

bool BddTargetStore_Wipe(void)
{
    return false;
}
