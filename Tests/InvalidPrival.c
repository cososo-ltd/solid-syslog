#include "InvalidPrival.h"

#include <stdint.h>

#include "SolidSyslog.h"
#include "SolidSyslogPrival.h"

void InvalidPrival_SetFacility(struct SolidSyslogMessage* message, uint32_t facility)
{
    message->Facility = (enum SolidSyslogFacility) facility;
}

void InvalidPrival_SetSeverity(struct SolidSyslogMessage* message, uint32_t severity)
{
    message->Severity = (enum SolidSyslogSeverity) severity;
}
