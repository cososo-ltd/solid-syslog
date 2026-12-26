#ifndef ZEPHYRLOGFAKE_H
#define ZEPHYRLOGFAKE_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    void ZephyrLogFake_Reset(void);

    /* What the LOG_ macros call: the level, and the text as printf would write it. */
    void ZephyrLogFake_Write(int level, const char* format, ...);

    int ZephyrLogFake_WriteCount(void);
    /* The level and the text of the last line written. */
    int ZephyrLogFake_LastLevel(void);
    const char* ZephyrLogFake_LastText(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRLOGFAKE_H */
