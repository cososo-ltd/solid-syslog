#ifndef ZEPHYRSEMFAKE_H
#define ZEPHYRSEMFAKE_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct k_sem;

    void ZephyrSemFake_Reset(void);

    unsigned ZephyrSemFake_GiveCallCount(void);

    const struct k_sem* ZephyrSemFake_LastGiven(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRSEMFAKE_H */
