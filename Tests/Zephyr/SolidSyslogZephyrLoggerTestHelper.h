#ifndef SOLIDSYSLOGZEPHYRLOGGERTESTHELPER_H
#define SOLIDSYSLOGZEPHYRLOGGERTESTHELPER_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* Runs the logger's init hook, as Zephyr does before main. */
    void ZephyrLoggerTestHelper_Init(void);

    /* Releases every pool slot the init hook drew. A device never does. */
    void ZephyrLoggerTestHelper_Teardown(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* SOLIDSYSLOGZEPHYRLOGGERTESTHELPER_H */
