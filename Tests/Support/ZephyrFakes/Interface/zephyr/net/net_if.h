/* A test stand-in for Zephyr's <zephyr/net/net_if.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_NET_NET_IF_H_
#define ZEPHYR_FAKES_ZEPHYR_NET_NET_IF_H_

#include <zephyr/net/net_ip.h>

#ifdef __cplusplus
extern "C"
{
#endif

    struct net_if;

    enum net_addr_state
    {
        NET_ADDR_ANY_STATE = -1,
        NET_ADDR_TENTATIVE = 0,
        NET_ADDR_PREFERRED = 1,
        NET_ADDR_DEPRECATED = 2
    };

    typedef void (*net_if_cb_t)(struct net_if* iface, void* user_data);

    void net_if_foreach(net_if_cb_t cb, void* user_data);

    struct net_in_addr* net_if_ipv4_get_global_addr(struct net_if* iface, enum net_addr_state addr_state);

    /* With *iface NULL every interface is looked at. */
    struct net_in6_addr* net_if_ipv6_get_global_addr(enum net_addr_state state, struct net_if** iface);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_NET_NET_IF_H_ */
