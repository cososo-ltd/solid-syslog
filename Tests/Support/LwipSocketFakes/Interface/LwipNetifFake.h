#ifndef LWIPNETIFFAKE_H
#define LWIPNETIFFAKE_H

#include "SolidSyslogExternC.h"

#include <stdint.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Leaves the device with no interface. */
    void LwipNetifFake_Reset(void);

    /* Adds an interface whose IPv4 address is this dotted literal. */
    void LwipNetifFake_AddIpv4Interface(const char* literal);

    /* Adds an interface holding this IPv6 address, sixteen bytes in network
     * order, in its last address slot and in this state: IP6_ADDR_PREFERRED,
     * IP6_ADDR_TENTATIVE and the rest. */
    void LwipNetifFake_AddIpv6Interface(const uint8_t* address, uint8_t state);

    /* The core lock LOCK_TCPIP_CORE takes and UNLOCK_TCPIP_CORE gives back. */
    unsigned LwipNetifFake_CoreLockCount(void);
    unsigned LwipNetifFake_CoreUnlockCount(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* LWIPNETIFFAKE_H */
