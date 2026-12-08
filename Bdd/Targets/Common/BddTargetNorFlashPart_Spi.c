/* The store's NOR flash as the library's SpiNorFlash pack over the bus the
 * board supplies - see BddTargetNorFlashPart.h. */

#include "BddTargetNorFlashPart.h"

#include "BddTargetBoardSpiNorFlashBus.h"
#include "SolidSyslogSpiNorFlash.h"

struct SolidSyslogNorFlash* BddTargetNorFlashPart_Start(void)
{
    const struct SolidSyslogSpiNorFlashConfig config = {BddTargetBoardSpiNorFlashBus_Take()};
    return SolidSyslogSpiNorFlash_Create(&config);
}

void BddTargetNorFlashPart_Stop(struct SolidSyslogNorFlash* flash)
{
    SolidSyslogSpiNorFlash_Destroy(flash);
}
