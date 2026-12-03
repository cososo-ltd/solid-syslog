#include "ZephyrHostnameFake.h"

#include <zephyr/net/hostname.h>

static const char* hostnameFakeHostname = "";

void ZephyrHostnameFake_SetHostname(const char* hostname)
{
    hostnameFakeHostname = hostname;
}

const char* net_hostname_get(void)
{
    return hostnameFakeHostname;
}
