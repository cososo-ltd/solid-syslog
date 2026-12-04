#ifndef ZEPHYRTLSREFUSALFAKE_H
#define ZEPHYRTLSREFUSALFAKE_H

#include <stdint.h>

#include "SolidSyslogExternC.h"
#include "SolidSyslogTlsStreamErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Stands in for whichever of the pack's refusal units a build has, so the
     * stream's tests see what it asks of one. */
    void ZephyrTlsRefusalFake_Reset(void);

    /* The detail the next refusal is given. Defaults to HANDSHAKE_REJECTED. */
    void ZephyrTlsRefusalFake_SetDetail(enum SolidSyslogTlsStreamErrors detail);
    unsigned ZephyrTlsRefusalFake_DetailCallCount(void);
    uint32_t ZephyrTlsRefusalFake_LastVerdictAskedAbout(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRTLSREFUSALFAKE_H */
