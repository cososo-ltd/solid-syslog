#ifndef BDD_TARGET_NOR_FLASH_PART_H
#define BDD_TARGET_NOR_FLASH_PART_H

#include "SolidSyslogExternC.h"

struct SolidSyslogNorFlash;

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* The NOR flash a store with no filesystem is kept on, as the library's
     * NorFlash role. A target defines both for the flash it has. */

    /* Starts the flash. Answers the library's Null flash for one that did not
     * start. */
    struct SolidSyslogNorFlash* BddTargetNorFlashPart_Start(void);

    /* Lets go of a flash that started. */
    void BddTargetNorFlashPart_Stop(struct SolidSyslogNorFlash * flash);

SOLIDSYSLOG_EXTERN_C_END

#endif /* BDD_TARGET_NOR_FLASH_PART_H */
