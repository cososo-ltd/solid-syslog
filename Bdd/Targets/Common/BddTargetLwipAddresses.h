#ifndef BDD_TARGET_LWIP_ADDRESSES_H
#define BDD_TARGET_LWIP_ADDRESSES_H

struct netif;

/* The addresses an lwIP target's interface has beyond the IPv4 one netif_add
 * gave it. Two files define this function and the build takes one of them:
 * BddTargetLwipAddresses_Ipv4.c, for a stack built without IPv6, where there
 * are none, and BddTargetLwipAddresses_DualStack.c, for a stack built with
 * both families, where the interface is given a link-local address and the
 * board's own.
 *
 * Called on the tcpip thread, after netif_add. */
void BddTargetLwipAddresses_BringUp(struct netif* networkInterface);

#endif /* BDD_TARGET_LWIP_ADDRESSES_H */
