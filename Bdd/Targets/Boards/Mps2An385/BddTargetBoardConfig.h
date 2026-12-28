#ifndef BDD_TARGET_BOARD_CONFIG_H
#define BDD_TARGET_BOARD_CONFIG_H

/* Facts about the board that a target's configuration headers need at compile
 * time, as macros because the kernel configuration reads them in the
 * preprocessor. Every board directory under Bdd/Targets/Boards/ has a header
 * of this name defining the same macros, so the kernel configuration and the
 * CMSIS device header both take each fact from here.
 *
 * This one is the QEMU mps2-an385 machine, a Cortex-M3. */

/* The core clock, which the kernel divides down to its tick. */
#define BDD_TARGET_BOARD_CPU_CLOCK_HZ 25000000

/* The NVIC implements the top three bits of each 8-bit priority field. */
#define BDD_TARGET_BOARD_NVIC_PRIO_BITS 3

/* The board's network, each address as the octets a stack's initialiser
 * takes. The targets do not rely on DHCP from QEMU's user-mode network, slirp,
 * so the address is the one slirp would have handed out. Its gateway routes to
 * the QEMU host, and its DNS forwarder is at the next address. */
#define BDD_TARGET_BOARD_IP_OCTETS 10U, 0U, 2U, 15U
#define BDD_TARGET_BOARD_NETMASK_OCTETS 255U, 255U, 255U, 0U
#define BDD_TARGET_BOARD_GATEWAY_OCTETS 10U, 0U, 2U, 2U
#define BDD_TARGET_BOARD_DNS_OCTETS 10U, 0U, 2U, 3U

/* A locally administered unicast hardware address. */
#define BDD_TARGET_BOARD_MAC_OCTETS 0x02U, 0x00U, 0x00U, 0x00U, 0x00U, 0x01U

/* The syslog oracle's address as the board sees it: the slirp gateway, since
 * the oracle listens on the QEMU host. It is given twice, as octets and as the
 * text a resolver takes, because the preprocessor cannot derive one from the
 * other. */
#define BDD_TARGET_BOARD_ORACLE_OCTETS 10U, 0U, 2U, 2U
#define BDD_TARGET_BOARD_ORACLE_ADDRESS "10.0.2.2"

/* The same network over IPv6, for a target built to reach either family: the
 * board's address and the oracle's as the board sees it, each as the four
 * 32-bit words of the address in host order. slirp gives the network the
 * prefix fec0::/64 and stands the QEMU host at ::2 in it. The board does not
 * configure itself from slirp's router advertisements, so its address is one
 * it is given, in that prefix. Only this board states these two: it is the one
 * board a dual-stack target is built for. */
#define BDD_TARGET_BOARD_IPV6_WORDS 0xFEC00000UL, 0UL, 0UL, 0x15UL
#define BDD_TARGET_BOARD_ORACLE_IPV6_WORDS 0xFEC00000UL, 0UL, 0UL, 0x2UL

/* The disk, as BddTargetBoardDisk.h presents it: 16384 sectors of 512 B, which
 * is 8 MiB. Large enough for the store-and-forward, capacity and power-cycle
 * scenarios that exercise multi-block files, and clear of the ~4085-cluster
 * FAT12/16 boundary so both FAT formatters land FAT16. */
#define BDD_TARGET_BOARD_DISK_SECTOR_SIZE 512
#define BDD_TARGET_BOARD_DISK_SECTOR_COUNT 16384

#endif /* BDD_TARGET_BOARD_CONFIG_H */
