#ifndef INVALIDPRIVAL_H
#define INVALIDPRIVAL_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogMessage;

    /* Give a message a facility or severity that is not an enumerator. The
     * conversion is made in C, where it is defined; the same cast in C++ is
     * undefined behaviour. */
    void InvalidPrival_SetFacility(struct SolidSyslogMessage * message, uint32_t facility);
    void InvalidPrival_SetSeverity(struct SolidSyslogMessage * message, uint32_t severity);

SOLIDSYSLOG_EXTERN_C_END

#endif /* INVALIDPRIVAL_H */
