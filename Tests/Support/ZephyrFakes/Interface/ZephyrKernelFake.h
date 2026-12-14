#ifndef ZEPHYRKERNELFAKE_H
#define ZEPHYRKERNELFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    void ZephyrKernelFake_Reset(void);

    void ZephyrKernelFake_SetUptimeMilliseconds(int64_t milliseconds);

    struct k_thread;

    unsigned ZephyrKernelFake_JoinCallCount(void);
    const struct k_thread* ZephyrKernelFake_LastJoined(void);
    /** Whether the last k_thread_join was handed K_FOREVER. */
    bool ZephyrKernelFake_LastJoinWaitedForever(void);
    /** Runs inside k_thread_join, where the thread joined would be finishing. */
    void ZephyrKernelFake_SetJoinHook(void (*hook)(void));

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRKERNELFAKE_H */
