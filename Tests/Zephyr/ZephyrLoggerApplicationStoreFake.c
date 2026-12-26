#include "ZephyrLoggerApplicationFake.h"

#include <stdbool.h>

#include "SolidSyslogZephyrLoggerApplication.h"

/* Linked only into a suite whose logger asks, as an application defines the
 * function only in a build whose Kconfig has the logger ask. */
static bool applicationFakeStoreIsReady = true;

void ZephyrLoggerApplicationFake_SetStoreReady(bool isReady)
{
    applicationFakeStoreIsReady = isReady;
}

bool SolidSyslogZephyrLogger_IsStoreReady(void)
{
    return applicationFakeStoreIsReady;
}
