#ifndef LWIPNETIFFAKE_H
#define LWIPNETIFFAKE_H

#include "SolidSyslogExternC.h"

#include <stdint.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Stands in for the stack's interface list, which lwIP's IPv6 parser reads
     * to turn the zone of a literal, "fe80::1%en0", into an interface's index.
     * netif_find reads core state, so the fake holds it to the marshalling
     * rail as every other faked lwIP call is held. */
    void LwipNetifFake_Reset(void);

    /* netif_find answers this name with an interface of this index, and finds
     * none for any other name. Until it is called every name finds none. */
    void LwipNetifFake_SetInterface(const char* name, uint8_t index);

    unsigned LwipNetifFake_NetifFindCallCount(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* LWIPNETIFFAKE_H */
