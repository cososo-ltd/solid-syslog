#include "ZephyrLoggerApplicationErrorFake.h"

#include <stddef.h>

#include "SolidSyslogError.h"
#include "SolidSyslogZephyrLoggerApplication.h"

/* Linked only into a suite whose logger gives its faults to the application,
 * as an application defines the function only in a build whose Kconfig does. */
static int applicationErrorFakeHandleCallCount;
static const struct SolidSyslogErrorSource* applicationErrorFakeFirstSource;
static uint16_t applicationErrorFakeFirstCategory;

void ZephyrLoggerApplicationErrorFake_Reset(void)
{
    applicationErrorFakeHandleCallCount = 0;
    applicationErrorFakeFirstSource = NULL;
    applicationErrorFakeFirstCategory = 0U;
}

void SolidSyslogZephyrLogger_HandleError(const struct SolidSyslogErrorEvent* event)
{
    if (applicationErrorFakeHandleCallCount == 0)
    {
        applicationErrorFakeFirstSource = event->Source;
        applicationErrorFakeFirstCategory = event->Category;
    }
    applicationErrorFakeHandleCallCount++;
}

int ZephyrLoggerApplicationErrorFake_HandleCallCount(void)
{
    return applicationErrorFakeHandleCallCount;
}

const struct SolidSyslogErrorSource* ZephyrLoggerApplicationErrorFake_FirstSource(void)
{
    return applicationErrorFakeFirstSource;
}

uint16_t ZephyrLoggerApplicationErrorFake_FirstCategory(void)
{
    return applicationErrorFakeFirstCategory;
}
