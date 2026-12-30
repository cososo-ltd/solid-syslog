#ifndef ZEPHYRNETIFFAKE_H
#define ZEPHYRNETIFFAKE_H

#include <stdbool.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Leaves the device with no interface. */
    void ZephyrNetIfFake_Reset(void);

    /* Adds an interface that has, or has not, a preferred global address in
     * each family. An address is answered only to a caller asking for the
     * preferred state. */
    void ZephyrNetIfFake_AddInterface(bool hasIpv4, bool hasIpv6);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRNETIFFAKE_H */
