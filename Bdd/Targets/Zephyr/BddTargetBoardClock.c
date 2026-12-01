/* The Zephyr target's clock - see BddTargetBoardClock.h.
 *
 * The target has no time-of-day clock yet, so there is none to set or read. */
#include "BddTargetBoardClock.h"

#include <string.h>

bool BddTargetBoardClock_Set(uint32_t secondsSinceEpoch)
{
    (void) secondsSinceEpoch;
    return false;
}

bool BddTargetBoardClock_IsSet(void)
{
    return false;
}

void BddTargetBoardClock_GetTimestamp(struct SolidSyslogTimestamp* timestamp)
{
    (void) memset(timestamp, 0, sizeof(*timestamp));
}
