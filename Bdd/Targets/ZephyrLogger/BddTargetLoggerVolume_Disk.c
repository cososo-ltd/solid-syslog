/* The volume of a store in files: LittleFS over the Zephyr target's disk.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerVolume.h"

#include "BddTargetFileStore.h"

void BddTargetLoggerVolume_Mount(void)
{
    (void) BddTargetFileStore_Mount();
}
