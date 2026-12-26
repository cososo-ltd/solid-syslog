#ifndef ZEPHYRLOGGERAPPLICATIONSDFAKE_H
#define ZEPHYRLOGGERAPPLICATIONSDFAKE_H

#include <stddef.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* The structured data of an application that adds two elements to every
     * record: [first@32473 detail="one"] and [second@32473 detail="two"]. */

    /* The application answers with an element for each index. */
    void ZephyrLoggerApplicationSdFake_Reset(void);

    /* The application answers NULL for this index from now on. */
    void ZephyrLoggerApplicationSdFake_LeaveOut(size_t index);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRLOGGERAPPLICATIONSDFAKE_H */
