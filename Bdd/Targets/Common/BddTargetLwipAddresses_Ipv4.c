/* The interface of a target whose stack is built for IPv4 alone - see
 * BddTargetLwipAddresses.h. It has its one address from netif_add, so there
 * is nothing to bring up. */

#include "BddTargetLwipAddresses.h"

void BddTargetLwipAddresses_BringUp(struct netif* networkInterface)
{
    (void) networkInterface;
}
