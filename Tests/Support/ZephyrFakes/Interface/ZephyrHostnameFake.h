#ifndef ZEPHYRHOSTNAMEFAKE_H
#define ZEPHYRHOSTNAMEFAKE_H

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* The name net_hostname_get answers. The fake keeps the pointer. */
    void ZephyrHostnameFake_SetHostname(const char* hostname);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRHOSTNAMEFAKE_H */
