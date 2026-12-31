#ifndef RESOLVERFAKE_H
#define RESOLVERFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogAddressChoice.h"
#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogResolver;

    /* A Resolver that answers true to every host, unless told to fail, and
     * writes nothing into the address: a fixed destination the stream fake
     * treats as a token. One instance; what it remembers runs from the last
     * Reset. */
    struct SolidSyslogResolver* ResolverFake_Get(void);
    void ResolverFake_Reset(void);
    int ResolverFake_ResolveCallCount(void);
    enum SolidSyslogAddressChoice ResolverFake_LastChoice(void);
    void ResolverFake_SetFails(bool value);

SOLIDSYSLOG_EXTERN_C_END

#endif /* RESOLVERFAKE_H */
