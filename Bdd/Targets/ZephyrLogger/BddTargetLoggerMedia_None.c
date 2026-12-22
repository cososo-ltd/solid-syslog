/* The media of a build whose store is not directly on a flash partition. No
 * board this build runs on keeps its store through a reset, so there is
 * nothing to wipe.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerMedia.h"

bool BddTargetLoggerMedia_Wipe(void)
{
    return true;
}
