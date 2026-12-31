#ifndef LWIPNETDBFAKE_H
#define LWIPNETDBFAKE_H

#include "SolidSyslogExternC.h"

#include <stdint.h>

#include "lwip/netdb.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    void LwipNetdbFake_Reset(void);

    /* The IPv4 address a successful lookup answers with, as a dotted literal.
     * Defaults to 0.0.0.0. */
    void LwipNetdbFake_SetIpv4Result(const char* literal);

    /* Makes a successful lookup answer with this IPv6 address, sixteen bytes
     * in network order, and this scope. */
    void LwipNetdbFake_SetIpv6Result(const uint8_t* address, uint32_t scopeId);

    /* The family stamped on the answer, in both ai_family and the sockaddr.
     * Defaults to AF_INET. Set it to AF_INET6 to hand back a result the hint
     * did not ask for, which the real stack narrows but the adapter must not
     * rely on it doing, or to a family the stack has no sockaddr for. */
    void LwipNetdbFake_SetResultFamily(int family);

    /* The value lwip_getaddrinfo returns. Default 0, a successful lookup; a
     * non-zero value is returned with no result, as upstream does. */
    void LwipNetdbFake_SetReturn(int value);

    /* A family the name has no address in: a lookup asking for that family
     * alone fails, as upstream fails one, and any other answers as before. */
    void LwipNetdbFake_SetFamilyWithNoAddress(int family);

    /* The value a lookup asking for an address as written (AI_NUMERICHOST)
     * returns. Defaults to EAI_NONAME: the host is a name. */
    void LwipNetdbFake_SetNumericHostReturn(int value);

    /* lwip_getaddrinfo spy. */
    unsigned LwipNetdbFake_GetAddrInfoCallCount(void);
    /* The hints of one call, counted from 0. */
    int LwipNetdbFake_HintsFamilyOfCall(unsigned call);
    int LwipNetdbFake_HintsFlagsOfCall(unsigned call);
    const char* LwipNetdbFake_LastNodename(void);
    const char* LwipNetdbFake_LastServname(void);
    int LwipNetdbFake_LastHintsFamily(void);

    /* lwip_freeaddrinfo spy. The count is what proves the adapter gave the
     * MEMP_NETDB entry back, on every path that obtained one. */
    unsigned LwipNetdbFake_FreeAddrInfoCallCount(void);
    const struct addrinfo* LwipNetdbFake_LastFreed(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* LWIPNETDBFAKE_H */
