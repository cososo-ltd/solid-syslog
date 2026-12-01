#ifndef ZEPHYRATOMICFAKE_H
#define ZEPHYRATOMICFAKE_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    void ZephyrAtomicFake_Reset(void);

    unsigned ZephyrAtomicFake_CasCallCount(void);

    /** Run @p hook once, at the start of the next atomic_cas, before it
     *  compares. A test uses it to change the value as another thread would
     *  between the adapter's read and its swap. */
    void ZephyrAtomicFake_SetCasHook(void (*hook)(void));

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRATOMICFAKE_H */
