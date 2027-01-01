#ifndef BDD_TARGET_LWIP_ADDRESSES_H
#define BDD_TARGET_LWIP_ADDRESSES_H

struct netif;

/* What an lwIP target's interface is given beyond what netif_add gave it.
 * Two files define this function and the build takes one of them:
 * BddTargetLwipAddresses_Ipv4.c, for a stack built without IPv6, where there
 * is nothing, and BddTargetLwipAddresses_DualStack.c, for a stack built with
 * both families, where the interface is given its IPv6 output, a link-local
 * address and the board's own.
 *
 * Called on the tcpip thread, after netif_add. */
void BddTargetLwipAddresses_BringUp(struct netif* networkInterface);

#endif /* BDD_TARGET_LWIP_ADDRESSES_H */
