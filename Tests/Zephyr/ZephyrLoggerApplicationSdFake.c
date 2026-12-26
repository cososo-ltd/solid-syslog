#include "ZephyrLoggerApplicationSdFake.h"

#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogSdElement.h"
#include "SolidSyslogSdValue.h"
#include "SolidSyslogStructuredDataDefinition.h"
#include "SolidSyslogZephyrLoggerApplication.h"

/* Linked only into a suite whose Kconfig has the application add structured
 * data, as an application defines the function only in a build that does. */
enum
{
    /* IANA's enterprise number for examples. */
    APPLICATION_SD_FAKE_ENTERPRISE_NUMBER = 32473,
    APPLICATION_SD_FAKE_COUNT = 2
};

static void ApplicationSdFake_FormatFirst(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element);
static void ApplicationSdFake_FormatSecond(
    struct SolidSyslogStructuredData* base,
    struct SolidSyslogSdElement* element
);

static struct SolidSyslogStructuredData applicationSdFakeElements[APPLICATION_SD_FAKE_COUNT] = {
    {ApplicationSdFake_FormatFirst},
    {ApplicationSdFake_FormatSecond},
};
static bool applicationSdFakeIsLeftOut[APPLICATION_SD_FAKE_COUNT];

void ZephyrLoggerApplicationSdFake_Reset(void)
{
    for (size_t index = 0U; index < (size_t) APPLICATION_SD_FAKE_COUNT; index++)
    {
        applicationSdFakeIsLeftOut[index] = false;
    }
}

void ZephyrLoggerApplicationSdFake_LeaveOut(size_t index)
{
    applicationSdFakeIsLeftOut[index] = true;
}

struct SolidSyslogStructuredData* SolidSyslogZephyrLogger_GetStructuredData(size_t index)
{
    struct SolidSyslogStructuredData* element = NULL;
    if (!applicationSdFakeIsLeftOut[index])
    {
        element = &applicationSdFakeElements[index];
    }
    return element;
}

static void ApplicationSdFake_FormatFirst(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element)
{
    (void) base;
    SolidSyslogSdElement_Begin(element, "first", APPLICATION_SD_FAKE_ENTERPRISE_NUMBER);
    SolidSyslogSdValue_String(SolidSyslogSdElement_Param(element, "detail"), "one");
    SolidSyslogSdElement_End(element);
}

static void ApplicationSdFake_FormatSecond(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element)
{
    (void) base;
    SolidSyslogSdElement_Begin(element, "second", APPLICATION_SD_FAKE_ENTERPRISE_NUMBER);
    SolidSyslogSdValue_String(SolidSyslogSdElement_Param(element, "detail"), "two");
    SolidSyslogSdElement_End(element);
}
