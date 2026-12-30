/* The target wired to reach a destination of either family - see
 * BddTargetCmsisAddressing.h. The stack is built with IPv6 as well as IPv4. */

#include "BddTargetCmsisAddressing.h"

#include "SolidSyslogLwipSocketDualStackDatagram.h"
#include "SolidSyslogLwipSocketDualStackResolver.h"

#include <stddef.h>

struct SolidSyslogResolver* BddTargetCmsisAddressing_CreateResolver(void)
{
    return SolidSyslogLwipSocketDualStackResolver_Create();
}

void BddTargetCmsisAddressing_DestroyResolver(struct SolidSyslogResolver* resolver)
{
    SolidSyslogLwipSocketDualStackResolver_Destroy(resolver);
}

struct SolidSyslogDatagram* BddTargetCmsisAddressing_CreateDatagram(void)
{
    return SolidSyslogLwipSocketDualStackDatagram_Create(NULL);
}

void BddTargetCmsisAddressing_DestroyDatagram(struct SolidSyslogDatagram* datagram)
{
    SolidSyslogLwipSocketDualStackDatagram_Destroy(datagram);
}
