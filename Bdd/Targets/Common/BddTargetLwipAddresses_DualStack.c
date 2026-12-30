/* The interface of a target whose stack is built with IPv6 as well as IPv4 -
 * see BddTargetLwipAddresses.h. It is given a link-local address and the
 * board's own. */

#include "BddTargetLwipAddresses.h"

#include "BddTargetBoardConfig.h"

#include "lwip/ip_addr.h"
#include "lwip/netif.h"

/* IPADDR6_INIT_HOST counts its arguments before expanding them, so the
 * board's four-word macro has to pass through one more expansion. It is the
 * initialiser that takes the words in host order, as the board gives them. */
#define IPV6_ADDRESS_FROM_HOST_WORDS(words) IPADDR6_INIT_HOST(words)

enum
{
    LINK_LOCAL_ADDRESS_INDEX = 0,
    BOARD_ADDRESS_INDEX = 1,
    DERIVE_FROM_HARDWARE_ADDRESS = 1
};

/* Both addresses go straight to preferred, with no duplicate address
 * detection ahead of them: the board is given its address, as it is given its
 * IPv4 one, and a tentative address would refuse the first record a scenario
 * sends. */
void BddTargetLwipAddresses_BringUp(struct netif* networkInterface)
{
    const ip_addr_t boardAddress = IPV6_ADDRESS_FROM_HOST_WORDS(BDD_TARGET_BOARD_IPV6_WORDS);

    netif_create_ip6_linklocal_address(networkInterface, DERIVE_FROM_HARDWARE_ADDRESS);
    netif_ip6_addr_set_state(networkInterface, LINK_LOCAL_ADDRESS_INDEX, IP6_ADDR_PREFERRED);
    netif_ip6_addr_set(networkInterface, BOARD_ADDRESS_INDEX, ip_2_ip6(&boardAddress));
    netif_ip6_addr_set_state(networkInterface, BOARD_ADDRESS_INDEX, IP6_ADDR_PREFERRED);
}
