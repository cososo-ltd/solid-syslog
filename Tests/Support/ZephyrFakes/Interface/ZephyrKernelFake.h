#ifndef ZEPHYRKERNELFAKE_H
#define ZEPHYRKERNELFAKE_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    void ZephyrKernelFake_Reset(void);

    void ZephyrKernelFake_SetUptimeMilliseconds(int64_t milliseconds);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRKERNELFAKE_H */
