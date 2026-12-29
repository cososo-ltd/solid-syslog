/* lwIP options for the FreeRTOS + lwIP BDD target.
 *
 * A NO_SYS=0 runtime: lwIP runs its own "tcpip" thread, the board's netif
 * (BddTargetBoardNetif.h) drives the wire, and the SolidSyslog LwipRaw adapters
 * reach the core through a marshal that takes the core lock. Only lwIP's Raw
 * API is used (the adapters call udp_ / tcp_ functions through the marshal),
 * so the sequential netconn / socket API stays off. The tcpip thread exists
 * for RX delivery (tcpip_input), timeouts and the netif bring-up only.
 *
 * Memory is managed in lwIP's pools, with no libc malloc, so the footprint is
 * static, as an integrator would ship it. */
#ifndef SOLIDSYSLOG_FREERTOS_LWIP_LWIPOPTS_H
#define SOLIDSYSLOG_FREERTOS_LWIP_LWIPOPTS_H

#include "BddTargetBoardConfig.h"

/* --- OS abstraction (NO_SYS=0: tcpip thread + FreeRTOS sys_arch) ------- */
#define NO_SYS 0
#define SYS_LIGHTWEIGHT_PROT 1
#define LWIP_TCPIP_CORE_LOCKING 1
/* Raw API only - no sequential netconn / BSD-socket API. */
#define LWIP_NETCONN 0
#define LWIP_SOCKET 0

/* tcpip thread. Priorities are numeric here: lwipopts.h is processed via
 * lwip/opt.h before any FreeRTOS header, so configMAX_PRIORITIES (7) is not
 * visible - TCPIP_THREAD_PRIO 6 == configMAX_PRIORITIES - 1, above the
 * netif's RX task (configMAX_PRIORITIES - 2 == 5, set by the board's netif).
 * TCPIP_THREAD_STACKSIZE is in BYTES (LWIP_FREERTOS_THREAD_STACKSIZE_IS_
 * STACKWORDS defaults to 0, so the sys_arch divides by sizeof(StackType_t)). */
/* lwIP's api/err.c maps err_t to errno; pull the E* codes from newlib's
 * <errno.h> rather than have lwIP provide its own (which would clash with
 * newlib's definitions). */
#define LWIP_ERRNO_STDINCLUDE 1

#define TCPIP_THREAD_NAME "tcpip"
#define TCPIP_THREAD_STACKSIZE 4096
#define TCPIP_THREAD_PRIO 6
#define TCPIP_MBOX_SIZE 8
#define DEFAULT_RAW_RECVMBOX_SIZE 8
#define DEFAULT_UDP_RECVMBOX_SIZE 8
#define DEFAULT_TCP_RECVMBOX_SIZE 8
#define DEFAULT_ACCEPTMBOX_SIZE 8

/* --- Protocol surface ------------------------------------------------- */
#define LWIP_IPV4 1
/* IPv6 is in the stack only where the build asks for the target that reaches
 * either family, which defines BDD_TARGET_LWIP_IPV6 as 1 - see CMakeLists.txt.
 * The board is given its IPv6 address as it is given its IPv4 one, so nothing
 * takes one from the network: no autoconfiguration. Router solicitation stays
 * at lwIP's default of on, because nd6.c does not compile under -Werror with
 * it off; what a router answers is not used for an address. Multicast listener
 * discovery is off: the target joins no group, and lwIP takes a solicitation
 * for one of its own addresses without it. */
#ifndef BDD_TARGET_LWIP_IPV6
#define BDD_TARGET_LWIP_IPV6 0
#endif
#define LWIP_IPV6 BDD_TARGET_LWIP_IPV6
#define LWIP_IPV6_AUTOCONFIG 0
#define LWIP_IPV6_MLD 0
#define LWIP_RAW 1
#define LWIP_UDP 1
#define LWIP_TCP 1
#define LWIP_ARP 1
#define LWIP_DHCP 0
#define LWIP_ICMP 1
#define LWIP_IGMP 0

/* --- DNS (local hostlist only) ---------------------------------------- */
/* LWIP_DNS on so SolidSyslogLwipRawDnsResolver can resolve the oracle by name
 * ("syslog-ng") instead of the numeric 10.0.2.2 it was pinned to. We do NOT
 * configure a DNS server: the QEMU slirp forwarder (10.0.2.3) would resolve the
 * "syslog-ng" docker alias to a docker-bridge IP the guest has no route to -
 * only 10.0.2.2 (slirp NAT -> shared-namespace host loopback) reaches the
 * oracle. So we map the name statically via DNS_LOCAL_HOSTLIST: dns_gethostbyname
 * consults the hostlist before any server and returns ERR_OK synchronously for a
 * hit, so the resolve never leaves the guest. This exercises only the resolver's
 * synchronous local-hostlist branch end-to-end; the async / over-the-wire /
 * timeout branches are unit-tested (Tests/Lwip/SolidSyslogLwipRawDnsResolverTest)
 * - slirp cannot hand the guest a reachable address for the docker alias.
 * DNS_LOCAL_HOSTLIST_INIT is expanded inside lwIP's dns.c, where
 * DNS_LOCAL_HOSTLIST_ELEM (lwip/dns.h) and IPADDR4_INIT_BYTES (lwip/ip_addr.h)
 * are in scope. The address is the board's - see BddTargetBoardConfig.h - and
 * reaches IPADDR4_INIT_BYTES through one more expansion, because that macro
 * counts its arguments before it expands them. */
#define LWIP_DNS 1
#define DNS_LOCAL_HOSTLIST 1
#define BDD_TARGET_HOSTLIST_ADDRESS(octets) IPADDR4_INIT_BYTES(octets)
#if LWIP_IPV6
/* With both families in the stack the name has an address in each, as a
 * collector on a dual-stack network does. dns_gethostbyname asks for the IPv4
 * one first, so that is the one the name answers with. */
#define BDD_TARGET_HOSTLIST_IPV6_ADDRESS(words) IPADDR6_INIT_HOST(words)
#define DNS_LOCAL_HOSTLIST_INIT                                                                         \
    {DNS_LOCAL_HOSTLIST_ELEM("syslog-ng", BDD_TARGET_HOSTLIST_ADDRESS(BDD_TARGET_BOARD_ORACLE_OCTETS)), \
     DNS_LOCAL_HOSTLIST_ELEM("syslog-ng", BDD_TARGET_HOSTLIST_IPV6_ADDRESS(BDD_TARGET_BOARD_ORACLE_IPV6_WORDS))}
#else
#define DNS_LOCAL_HOSTLIST_INIT \
    {DNS_LOCAL_HOSTLIST_ELEM("syslog-ng", BDD_TARGET_HOSTLIST_ADDRESS(BDD_TARGET_BOARD_ORACLE_OCTETS))}
#endif

/* etharp queues the first packet to a destination while ARP resolves it -
 * keep queueing on so the first UDP datagram after boot is not dropped
 * (mirrors the FreeRTOS-Plus-TCP first-packet ARP behaviour). */
#define ARP_QUEUEING 1

/* --- Memory: lwIP-managed static pools (no libc/posix heap) ----------- */
#define MEM_LIBC_MALLOC 0
#define MEMP_MEM_MALLOC 0
#define MEM_ALIGNMENT 4
#define MEM_SIZE (16 * 1024)

#define MEMP_NUM_UDP_PCB 4
#define MEMP_NUM_TCP_PCB 4
#define MEMP_NUM_TCP_PCB_LISTEN 2
#define MEMP_NUM_TCP_SEG 16
#define MEMP_NUM_PBUF 16
#define MEMP_NUM_RAW_PCB 2
#define MEMP_NUM_ARP_QUEUE 4
/* tcpip thread message pools: API callbacks (the marshal) + inbound packets
 * posted by the netif RX task via tcpip_input. */
#define MEMP_NUM_TCPIP_MSG_API 8
#define MEMP_NUM_TCPIP_MSG_INPKT 8

#define PBUF_POOL_SIZE 16

/* --- TCP sizing ------------------------------------------------------- */
#define TCP_MSS 1460
#define TCP_WND (4 * TCP_MSS)
#define TCP_SND_BUF (4 * TCP_MSS)
#define TCP_QUEUE_OOSEQ 0

/* --- Diagnostics ------------------------------------------------------ */
#define LWIP_STATS 0
#define LWIP_NETIF_API 0
#define LWIP_NETIF_STATUS_CALLBACK 0
#define LWIP_NETIF_LINK_CALLBACK 0
#define CHECKSUM_GEN_IP 1
#define CHECKSUM_GEN_UDP 1
#define CHECKSUM_GEN_TCP 1
#define CHECKSUM_CHECK_IP 1
#define CHECKSUM_CHECK_UDP 1
#define CHECKSUM_CHECK_TCP 1

#endif /* SOLIDSYSLOG_FREERTOS_LWIP_LWIPOPTS_H */
