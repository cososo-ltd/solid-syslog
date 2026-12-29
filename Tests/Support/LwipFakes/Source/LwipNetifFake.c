#include "LwipNetifFake.h"

#include <stddef.h>
#include <string.h>

#include "LwipFakeMarshalGuard.h"
#include "lwip/arch.h"
#include "lwip/netif.h"

static struct netif fakeNetif;
static const char* fakeNetifName = NULL;
static unsigned netifFindCallCount = 0U;

void LwipNetifFake_Reset(void)
{
    fakeNetifName = NULL;
    netifFindCallCount = 0U;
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
