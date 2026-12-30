#include "ZephyrNetIfFake.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include <zephyr/net/net_if.h>
#include <zephyr/net/net_ip.h>

enum
{
    NET_IF_FAKE_MAX_INTERFACES = 4
};

/* Upstream's is far larger. The adapters hold only its address. */
struct net_if
{
    bool HasIpv4;
    bool HasIpv6;
    struct net_in_addr Ipv4;
    struct net_in6_addr Ipv6;
};

static struct net_if netIfFakeInterfaces[NET_IF_FAKE_MAX_INTERFACES];
static unsigned netIfFakeCount;

void ZephyrNetIfFake_Reset(void)
{
    (void) memset(netIfFakeInterfaces, 0, sizeof(netIfFakeInterfaces));
    netIfFakeCount = 0U;
}

void ZephyrNetIfFake_AddInterface(bool hasIpv4, bool hasIpv6)
{
    if (netIfFakeCount < (unsigned) NET_IF_FAKE_MAX_INTERFACES)
    {
        netIfFakeInterfaces[netIfFakeCount].HasIpv4 = hasIpv4;
        netIfFakeInterfaces[netIfFakeCount].HasIpv6 = hasIpv6;
        netIfFakeCount++;
    }
}

void net_if_foreach(net_if_cb_t cb, void* user_data)
{
    for (unsigned i = 0U; i < netIfFakeCount; i++)
    {
        cb(&netIfFakeInterfaces[i], user_data);
    }
}

struct net_in_addr* net_if_ipv4_get_global_addr(struct net_if* iface, enum net_addr_state addr_state)
{
    struct net_in_addr* address = NULL;

    if ((iface != NULL) && iface->HasIpv4 && (addr_state == NET_ADDR_PREFERRED))
    {
        address = &iface->Ipv4;
    }

    return address;
}

struct net_in6_addr* net_if_ipv6_get_global_addr(enum net_addr_state state, struct net_if** iface)
{
    struct net_in6_addr* address = NULL;

    for (unsigned i = 0U; (i < netIfFakeCount) && (address == NULL); i++)
    {
        struct net_if* candidate = &netIfFakeInterfaces[i];
        bool wanted = (iface == NULL) || (*iface == NULL) || (*iface == candidate);

        if (wanted && candidate->HasIpv6 && (state == NET_ADDR_PREFERRED))
        {
            address = &candidate->Ipv6;
        }
    }

    return address;
}
