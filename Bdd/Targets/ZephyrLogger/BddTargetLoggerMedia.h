#ifndef BDD_TARGET_LOGGER_MEDIA_H
#define BDD_TARGET_LOGGER_MEDIA_H

#include <stdbool.h>

/* Leaves the media the store and its key are kept on as a new board has them,
 * for a board whose media survive the reset that starts each scenario. One
 * source file for a build whose store is directly on a flash partition, and
 * one for any other. Returns whether the media were left so. */
bool BddTargetLoggerMedia_Wipe(void);

#endif /* BDD_TARGET_LOGGER_MEDIA_H */
