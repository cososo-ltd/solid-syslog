#include "ZephyrLoggerApplicationFake.h"

#include "SolidSyslogCaptureState.h"
#include "SolidSyslogZephyrLoggerApplication.h"

/* Linked only into a suite whose logger asks, as an application defines the
 * function only in a build whose Kconfig has the logger ask. */
static enum SolidSyslogCaptureState applicationFakeCaptureState = SOLIDSYSLOG_CAPTURE_ON;

void ZephyrLoggerApplicationFake_SetCaptureState(enum SolidSyslogCaptureState state)
{
    applicationFakeCaptureState = state;
}

enum SolidSyslogCaptureState SolidSyslogZephyrLogger_GetCaptureState(void)
{
    return applicationFakeCaptureState;
}
