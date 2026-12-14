#ifndef BDDTARGETSWITCHCONFIG_H
#define BDDTARGETSWITCHCONFIG_H

#include "SolidSyslogExternC.h"

#include <stdbool.h>
#include <stdint.h>

SOLIDSYSLOG_EXTERN_C_BEGIN

    enum
    {
        BDD_TARGET_SWITCH_UDP,
        BDD_TARGET_SWITCH_TCP,
        BDD_TARGET_SWITCH_TLS,
        BDD_TARGET_SWITCH_COUNT,
    };

    void BddTargetSwitchConfig_SetByName(const char* name);
    uint8_t BddTargetSwitchConfig_Selector(void* context);
    /* tls and mtls share the same Switching slot (BDD_TARGET_SWITCH_TLS) so
     * the TLS sender / TLS stream / underlying TCP socket get reused across
     * the two modes. A target that shares them reads this for each
     * connection, to pick between the collector's TLS and mTLS ports and to
     * decide whether the client presents its credential. */
    bool BddTargetSwitchConfig_IsMtlsMode(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* BDDTARGETSWITCHCONFIG_H */
