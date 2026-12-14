#ifndef ZEPHYRSEMFAKE_H
#define ZEPHYRSEMFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct k_sem;

    void ZephyrSemFake_Reset(void);

    unsigned ZephyrSemFake_GiveCallCount(void);

    const struct k_sem* ZephyrSemFake_LastGiven(void);

    unsigned ZephyrSemFake_TakeCallCount(void);

    const struct k_sem* ZephyrSemFake_LastTaken(void);

    /** Whether the last k_sem_take was handed K_FOREVER. */
    bool ZephyrSemFake_LastTakeWaitedForever(void);

    /** The wait the last k_sem_take was handed, where it was not K_FOREVER. */
    int64_t ZephyrSemFake_LastTakeWaitMilliseconds(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRSEMFAKE_H */
