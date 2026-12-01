#ifndef ZEPHYRSOCKETFAKE_H
#define ZEPHYRSOCKETFAKE_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct zsock_addrinfo;

    void ZephyrSocketFake_Reset(void);

    /* The IPv4 address a successful lookup answers with, in host byte order.
     * Defaults to 0.0.0.0. */
    void ZephyrSocketFake_SetLookupResult(uint32_t address);

    /* The family stamped on the answer, in both ai_family and the socket
     * address. Defaults to NET_AF_INET. Any other value hands back an answer
     * the hint did not ask for. */
    void ZephyrSocketFake_SetLookupFamily(int family);

    /* The value zsock_getaddrinfo returns. Default 0, a successful lookup; any
     * other value is returned with no answer, as Zephyr does. */
    void ZephyrSocketFake_SetLookupReturn(int value);

    unsigned ZephyrSocketFake_GetAddrInfoCallCount(void);
    const char* ZephyrSocketFake_LastHost(void);
    const char* ZephyrSocketFake_LastService(void);
    int ZephyrSocketFake_LastHintsFamily(void);

    /* Zephyr takes the answer from the kernel heap, so the count is what
     * shows the adapter gave it back. */
    unsigned ZephyrSocketFake_FreeAddrInfoCallCount(void);
    const struct zsock_addrinfo* ZephyrSocketFake_LastFreed(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRSOCKETFAKE_H */
