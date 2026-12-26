#ifndef ZEPHYRLOGGERAPPLICATIONERRORFAKE_H
#define ZEPHYRLOGGERAPPLICATIONERRORFAKE_H

#include <stdint.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    struct SolidSyslogErrorSource;

    /* The application's SolidSyslogZephyrLogger_HandleError, for a suite
     * whose logger gives its faults to the application. */
    void ZephyrLoggerApplicationErrorFake_Reset(void);
    int ZephyrLoggerApplicationErrorFake_HandleCallCount(void);
    /* The first fault handed over since Reset. */
    const struct SolidSyslogErrorSource* ZephyrLoggerApplicationErrorFake_FirstSource(void);
    uint16_t ZephyrLoggerApplicationErrorFake_FirstCategory(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRLOGGERAPPLICATIONERRORFAKE_H */
