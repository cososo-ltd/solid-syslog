#ifndef ZEPHYRTLSPEERINSPECTIONFAKE_H
#define ZEPHYRTLSPEERINSPECTIONFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"
#include "SolidSyslogTlsStreamErrors.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Stands in for whichever of the pack's refusal units a build has, so the
     * stream's tests see what it asks of one. */
    void ZephyrTlsPeerInspectionFake_Reset(void);

    /* Whether the build can inspect a peer. Defaults to true. */
    void ZephyrTlsPeerInspectionFake_SetAvailable(bool available);

    /* The detail the next refusal is given. Defaults to HANDSHAKE_REJECTED. */
    void ZephyrTlsPeerInspectionFake_SetDetail(enum SolidSyslogTlsStreamErrors detail);
    unsigned ZephyrTlsPeerInspectionFake_DetailCallCount(void);
    uint32_t ZephyrTlsPeerInspectionFake_LastVerdictAskedAbout(void);

    /* What Watch answers: zero for watching, or the errno it was refused
     * with. Defaults to zero. */
    void ZephyrTlsPeerInspectionFake_SetWatchResult(int result);
    /* What Watch leaves in the caller's verdict, as Zephyr would during the
     * handshake. Defaults to nothing found. */
    void ZephyrTlsPeerInspectionFake_SetVerdictFound(uint32_t verdict);
    unsigned ZephyrTlsPeerInspectionFake_WatchCallCount(void);
    int ZephyrTlsPeerInspectionFake_LastWatchedSocket(void);
    /* What the caller's verdict held when Watch was last called. */
    uint32_t ZephyrTlsPeerInspectionFake_VerdictAtLastWatch(void);
    /* How many zsock_connect calls came before the last Watch. */
    unsigned ZephyrTlsPeerInspectionFake_ConnectCallsBeforeLastWatch(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRTLSPEERINSPECTIONFAKE_H */
