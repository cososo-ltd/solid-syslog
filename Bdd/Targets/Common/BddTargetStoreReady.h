#ifndef BDDTARGETSTOREREADY_H
#define BDDTARGETSTOREREADY_H

#include <stdbool.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Whether the target's store may be used, for SolidSyslogConfig's
       IsStoreReady. It starts ready; `set store-ready no` takes that away, as a
       volume not yet mounted would, and `set store-ready yes` gives it back. */
    void BddTargetStoreReady_Reset(void);
    bool BddTargetStoreReady_SetByName(const char* name, const char* value);
    /* A SolidSyslogStoreReadyFunction. */
    bool BddTargetStoreReady_Is(void* context);

SOLIDSYSLOG_EXTERN_C_END

#endif /* BDDTARGETSTOREREADY_H */
