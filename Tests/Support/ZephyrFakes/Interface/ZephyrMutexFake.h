#ifndef ZEPHYRMUTEXFAKE_H
#define ZEPHYRMUTEXFAKE_H

#include <stdbool.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct k_mutex;

    void ZephyrMutexFake_Reset(void);

    unsigned ZephyrMutexFake_InitCallCount(void);

    unsigned ZephyrMutexFake_LockCallCount(void);

    unsigned ZephyrMutexFake_UnlockCallCount(void);

    const struct k_mutex* ZephyrMutexFake_LastInitialised(void);

    const struct k_mutex* ZephyrMutexFake_LastLocked(void);

    const struct k_mutex* ZephyrMutexFake_LastUnlocked(void);

    /** Whether the last k_mutex_lock was handed K_FOREVER. The constant is a
     *  compound literal, which a C++ test cannot spell, so the fake compares. */
    bool ZephyrMutexFake_LastLockWaitedForever(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRMUTEXFAKE_H */
