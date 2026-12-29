#include "LwipNetifFake.h"

#include <stddef.h>
#include <string.h>

#include "lwip/ip4_addr.h"
#include "lwip/ip6_addr.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"
#include "lwip/sys.h"
#include "lwip/tcpip.h"

enum
{
    MAX_INTERFACES = 4
};

/* The globals upstream's netif.c and tcpip.c define. Neither is compiled into
   a host test exe. */
struct netif* netif_list = NULL;
struct netif* netif_default = NULL;
sys_mutex_t lock_tcpip_core = 0;

static struct netif interfaces[MAX_INTERFACES];
static unsigned interfaceCount = 0U;
static unsigned coreLockCount = 0U;
static unsigned coreUnlockCount = 0U;

static struct netif* AddInterface(void);

void LwipNetifFake_Reset(void)
{
    (void) memset(interfaces, 0, sizeof(interfaces));
    interfaceCount = 0U;
    netif_list = NULL;
    netif_default = NULL;
    coreLockCount = 0U;
    coreUnlockCount = 0U;
}

void LwipNetifFake_AddIpv4Interface(const char* literal)
{
    struct netif* netif = AddInterface();

    if (netif != NULL)
    {
        (void) ip4addr_aton(literal, ip_2_ip4(&netif->ip_addr));
        IP_SET_TYPE(&netif->ip_addr, IPADDR_TYPE_V4);
    }
}

void LwipNetifFake_AddIpv6Interface(const uint8_t* address, uint8_t state)
{
    struct netif* netif = AddInterface();

    if (netif != NULL)
    {
        ip_addr_t* slot = &netif->ip6_addr[LWIP_IPV6_NUM_ADDRESSES - 1];
        (void) memcpy(ip_2_ip6(slot)->addr, address, sizeof(ip_2_ip6(slot)->addr));
        IP_SET_TYPE(slot, IPADDR_TYPE_V6);
        netif->ip6_addr_state[LWIP_IPV6_NUM_ADDRESSES - 1] = state;
    }
}

/* Appended, so a walk that stops at the first interface misses the rest. */
static struct netif* AddInterface(void)
{
    struct netif* added = NULL;

    if (interfaceCount < (unsigned) MAX_INTERFACES)
    {
        added = &interfaces[interfaceCount];
        if (interfaceCount == 0U)
        {
            netif_list = added;
            netif_default = added;
        }
        else
        {
            interfaces[interfaceCount - 1U].next = added;
        }
        interfaceCount++;
    }

    return added;
}

unsigned LwipNetifFake_CoreLockCount(void)
{
    return coreLockCount;
}

unsigned LwipNetifFake_CoreUnlockCount(void)
{
    return coreUnlockCount;
}

/* NOLINTNEXTLINE(readability-non-const-parameter) -- the signature is lwIP's */
void sys_mutex_lock(sys_mutex_t* mutex)
{
    (void) mutex;
    coreLockCount++;
}

/* NOLINTNEXTLINE(readability-non-const-parameter) -- the signature is lwIP's */
void sys_mutex_unlock(sys_mutex_t* mutex)
{
    (void) mutex;
    coreUnlockCount++;
}
