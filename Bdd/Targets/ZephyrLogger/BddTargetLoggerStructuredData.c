/* The structured data this application adds to every record, which the
 * logger asks for as it is created: where the device is installed, as
 * [location@32473 site="Test bench"]. prj.conf says there is one.
 *
 * Target build only, so not host-tested: the BDD run covers it. */
#include "SolidSyslogSdElement.h"
#include "SolidSyslogSdValue.h"
#include "SolidSyslogStructuredDataDefinition.h"
#include "SolidSyslogZephyrLoggerApplication.h"

#include <stddef.h>

enum
{
    /* IANA's enterprise number for examples. */
    LOCATION_ENTERPRISE_NUMBER = 32473
};

static void FormatLocation(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element);

/* It has to exist before main, which is when the logger asks. */
static struct SolidSyslogStructuredData location = {FormatLocation};

struct SolidSyslogStructuredData* SolidSyslogZephyrLogger_GetStructuredData(size_t index)
{
    (void) index;
    return &location;
}

/* Runs for each record, on the thread that logs. */
static void FormatLocation(struct SolidSyslogStructuredData* base, struct SolidSyslogSdElement* element)
{
    (void) base;
    SolidSyslogSdElement_Begin(element, "location", LOCATION_ENTERPRISE_NUMBER);
    SolidSyslogSdValue_String(SolidSyslogSdElement_Param(element, "site"), "Test bench");
    SolidSyslogSdElement_End(element);
}
