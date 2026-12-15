/* For an image whose Kconfig leaves TLS out of the logger. */
#include "BddTargetLoggerTls.h"

void BddTargetLoggerTls_Register(void)
{
}

bool BddTargetLoggerTls_SetByName(const char* name, const char* value)
{
    (void) name;
    (void) value;
    return false;
}
