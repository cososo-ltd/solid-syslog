/* The media of a build whose store is directly on a flash partition: that
 * partition, and the one Zephyr's secure storage keeps the store's key on.
 *
 * The store fills a block from its start, so a sector whose first bytes are
 * erased holds nothing, and only the others are erased: a whole partition
 * erased a sector at a time would take most of a minute on the board's flash.
 * The key's partition is small and is erased whole. The logger and PSA still
 * hold what they read at boot, so the board is reset before it is used again.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerMedia.h"

#include <zephyr/devicetree.h>
#include <zephyr/storage/flash_map.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum
{
    SECTOR_BYTES = 4096,
    HEAD_BYTES = 16,
    ERASED_BYTE = 0xFF
};

static bool Media_EraseWhatIsWritten(uint8_t partitionId);
static bool Media_SectorHoldsNothing(const struct flash_area* area, off_t offset, bool* holdsNothing);
static bool Media_EraseAll(uint8_t partitionId);

bool BddTargetLoggerMedia_Wipe(void)
{
    bool storeWiped = Media_EraseWhatIsWritten(DT_FIXED_PARTITION_ID(DT_CHOSEN(solidsyslog_store_partition)));
    bool keyWiped = Media_EraseAll(DT_FIXED_PARTITION_ID(DT_CHOSEN(zephyr_secure_storage_its_partition)));
    return storeWiped && keyWiped;
}

static bool Media_EraseWhatIsWritten(uint8_t partitionId)
{
    const struct flash_area* area = NULL;
    bool ok = flash_area_open(partitionId, &area) == 0;
    if (ok)
    {
        for (off_t offset = 0; ok && (offset < (off_t) area->fa_size); offset += SECTOR_BYTES)
        {
            bool holdsNothing = false;
            ok = Media_SectorHoldsNothing(area, offset, &holdsNothing);
            if (ok && !holdsNothing)
            {
                ok = flash_area_erase(area, offset, SECTOR_BYTES) == 0;
            }
        }
        flash_area_close(area);
    }
    return ok;
}

static bool Media_SectorHoldsNothing(const struct flash_area* area, off_t offset, bool* holdsNothing)
{
    uint8_t head[HEAD_BYTES];
    uint8_t erased[HEAD_BYTES];
    (void) memset(erased, ERASED_BYTE, sizeof(erased));
    bool ok = flash_area_read(area, offset, head, sizeof(head)) == 0;
    *holdsNothing = ok && (memcmp(head, erased, sizeof(head)) == 0);
    return ok;
}

static bool Media_EraseAll(uint8_t partitionId)
{
    const struct flash_area* area = NULL;
    bool ok = flash_area_open(partitionId, &area) == 0;
    if (ok)
    {
        ok = flash_area_erase(area, 0, area->fa_size) == 0;
        flash_area_close(area);
    }
    return ok;
}
