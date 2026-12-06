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

    /* What Watch answers: zero for watching, or the errno it was refused
     * with. Defaults to zero. */
    void ZephyrTlsRefusalFake_SetWatchResult(int result);
    /* What Watch leaves in the caller's verdict, as Zephyr would during the
     * handshake. Defaults to nothing found. */
    void ZephyrTlsRefusalFake_SetVerdictFound(uint32_t verdict);
    unsigned ZephyrTlsRefusalFake_WatchCallCount(void);
    int ZephyrTlsRefusalFake_LastWatchedSocket(void);
    /* What the caller's verdict held when Watch was last called. */
    uint32_t ZephyrTlsRefusalFake_VerdictAtLastWatch(void);
    /* How many zsock_connect calls came before the last Watch. */
    unsigned ZephyrTlsRefusalFake_ConnectCallsBeforeLastWatch(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRTLSREFUSALFAKE_H */
