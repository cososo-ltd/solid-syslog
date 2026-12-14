#ifndef BDDTARGETSHAREDTLSSLOT_H
#define BDDTARGETSHAREDTLSSLOT_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* For a target whose tls and mtls transports share one TLS sender, and so
       one stream: what that stream reports as its version. It moves when the
       harness changes a TLS setting, in either mode, and when it changes
       between tls and mtls, so the sender reconnects on its next record. The
       mode takes the top bit, so the value is compared for a change and not
       for order. The shape is a TLS stream's version function. */
    uint32_t BddTargetSharedTlsSlot_GetStreamVersion(void* context);

SOLIDSYSLOG_EXTERN_C_END

#endif /* BDDTARGETSHAREDTLSSLOT_H */
