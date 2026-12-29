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

    /* Adds an interface to the stack's list whose IPv4 address is this dotted
     * literal. Until one is added the list is empty. */
    void LwipNetifFake_AddIpv4Interface(const char* literal);

    /* Adds an interface holding this IPv6 address, as a literal, in its last
     * address slot and in this state: IP6_ADDR_PREFERRED, IP6_ADDR_TENTATIVE
     * and the rest. */
    void LwipNetifFake_AddIpv6Interface(const char* literal, uint8_t state);

SOLIDSYSLOG_EXTERN_C_END

#endif /* LWIPNETIFFAKE_H */
