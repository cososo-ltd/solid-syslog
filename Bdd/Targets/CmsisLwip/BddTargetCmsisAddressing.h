#ifndef BDD_TARGET_CMSIS_ADDRESSING_H
#define BDD_TARGET_CMSIS_ADDRESSING_H

struct netif;
struct SolidSyslogDatagram;
struct SolidSyslogResolver;

/* The address families this build of the target reaches. Two files define
 * these functions and the build takes one of them:
 * BddTargetCmsisAddressing_Ipv4.c, for a target wired with the pack's IPv4
 * resolver and datagram on a stack built without IPv6, and
 * BddTargetCmsisAddressing_DualStack.c, for one wired with the pack's
 * dual-stack pair on a stack built with both families.
 *
 * The address and the TCP stream are the same class in both, so they stay in
 * main.c. */

/* Gives the interface whatever addresses this build has beyond the IPv4 one
 * netif_add gave it. Called on the tcpip thread, after netif_add. */
void BddTargetCmsisAddressing_BringUp(struct netif* networkInterface);

struct SolidSyslogResolver* BddTargetCmsisAddressing_CreateResolver(void);
void BddTargetCmsisAddressing_DestroyResolver(struct SolidSyslogResolver* resolver);

struct SolidSyslogDatagram* BddTargetCmsisAddressing_CreateDatagram(void);
void BddTargetCmsisAddressing_DestroyDatagram(struct SolidSyslogDatagram* datagram);

#endif /* BDD_TARGET_CMSIS_ADDRESSING_H */
