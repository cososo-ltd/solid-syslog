/* The store's NOR flash as the Zephyr pack's flash over the partition the
 * board's devicetree labels bdd_store_blocks - see BddTargetNorFlashPart.h. */
#include "BddTargetNorFlashPart.h"

#include "BddTargetBoardNorFlashStoreRun.h"
#include "SolidSyslogZephyrNorFlash.h"

#include <zephyr/storage/flash_map.h>

struct SolidSyslogNorFlash* BddTargetNorFlashPart_Start(void)
{
    const struct SolidSyslogZephyrNorFlashConfig config = {PARTITION_ID(bdd_store_blocks)};
    return SolidSyslogZephyrNorFlash_Create(&config);
}

void BddTargetNorFlashPart_Stop(struct SolidSyslogNorFlash* flash)
{
    SolidSyslogZephyrNorFlash_Destroy(flash);
}

/* The partition is the store's, all of it. */
struct BddTargetBoardNorFlashStoreRun BddTargetBoardNorFlashStoreRun_Within(size_t flashBlockCount)
{
    const struct BddTargetBoardNorFlashStoreRun run = {0U, flashBlockCount};
    return run;
}
