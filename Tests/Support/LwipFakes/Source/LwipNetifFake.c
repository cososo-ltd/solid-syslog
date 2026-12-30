#include "LwipNetifFake.h"

#include <stddef.h>
#include <string.h>

#include "LwipFakeMarshalGuard.h"
#include "lwip/arch.h"
#include "lwip/ip4_addr.h"
#include "lwip/ip6_addr.h"
#include "lwip/ip_addr.h"
#include "lwip/netif.h"

enum
{
    MAX_INTERFACES = 4
};

/* The globals upstream's netif.c defines, which no host test exe compiles. */
struct netif* netif_list = NULL;
struct netif* netif_default = NULL;

static struct netif interfaces[MAX_INTERFACES];
static unsigned interfaceCount = 0U;

static struct netif fakeNetif;
static const char* fakeNetifName = NULL;
static unsigned netifFindCallCount = 0U;

static struct netif* AddInterface(void);

void LwipNetifFake_Reset(void)
{
    fakeNetifName = NULL;
    netifFindCallCount = 0U;
    (void) memset(interfaces, 0, sizeof(interfaces));
    interfaceCount = 0U;
    netif_list = NULL;
    netif_default = NULL;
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

void LwipNetifFake_AddIpv6Interface(const char* literal, uint8_t state)
{
    struct netif* netif = AddInterface();

    if (netif != NULL)
    {
        ip_addr_t* slot = &netif->ip6_addr[LWIP_IPV6_NUM_ADDRESSES - 1];
        (void) ip6addr_aton(literal, ip_2_ip6(slot));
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

void LwipNetifFake_SetInterface(const char* name, uint8_t index)
{
    fakeNetifName = name;
    /* lwIP numbers interfaces from zero and indexes them from one. */
    fakeNetif.num = (u8_t) (index - 1U);
}

unsigned LwipNetifFake_NetifFindCallCount(void)
{
    return netifFindCallCount;
}

struct netif* netif_find(const char* name)
{
    LWIP_REQUIRE_MARSHAL_ACTIVE();
    netifFindCallCount++;
    struct netif* found = NULL;
    if ((fakeNetifName != NULL) && (strcmp(name, fakeNetifName) == 0))
    {
        found = &fakeNetif;
    }
    return found;
}
