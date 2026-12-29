/* The target wired for IPv4 alone - see BddTargetCmsisAddressing.h. */

#include "BddTargetCmsisAddressing.h"

#include "SolidSyslogLwipSocketDatagram.h"
#include "SolidSyslogLwipSocketResolver.h"

#include <stddef.h>

struct SolidSyslogResolver* BddTargetCmsisAddressing_CreateResolver(void)
{
    return SolidSyslogLwipSocketResolver_Create();
}

void BddTargetCmsisAddressing_DestroyResolver(struct SolidSyslogResolver* resolver)
{
    SolidSyslogLwipSocketResolver_Destroy(resolver);
}

struct SolidSyslogDatagram* BddTargetCmsisAddressing_CreateDatagram(void)
{
    return SolidSyslogLwipSocketDatagram_Create(NULL);
}

void BddTargetCmsisAddressing_DestroyDatagram(struct SolidSyslogDatagram* datagram)
{
    SolidSyslogLwipSocketDatagram_Destroy(datagram);
}
