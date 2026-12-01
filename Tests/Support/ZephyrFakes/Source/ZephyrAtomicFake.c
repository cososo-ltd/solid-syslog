#include "ZephyrAtomicFake.h"

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/sys/atomic.h>

static unsigned atomicFakeCasCount;
static void (*atomicFakeCasHook)(void);

void ZephyrAtomicFake_Reset(void)
{
    atomicFakeCasCount = 0;
    atomicFakeCasHook = NULL;
}

unsigned ZephyrAtomicFake_CasCallCount(void)
{
    return atomicFakeCasCount;
}

void ZephyrAtomicFake_SetCasHook(void (*hook)(void))
{
    atomicFakeCasHook = hook;
}

bool atomic_cas(atomic_t* target, atomic_val_t old_value, atomic_val_t new_value)
{
    atomicFakeCasCount++;
    if (atomicFakeCasHook != NULL)
    {
        void (*hook)(void) = atomicFakeCasHook;
        atomicFakeCasHook = NULL;
        hook();
    }
    bool swapped = (*target == old_value);
    if (swapped)
    {
        *target = new_value;
    }
    return swapped;
}

atomic_val_t atomic_get(const atomic_t* target)
{
    return *target;
}

atomic_val_t atomic_set(atomic_t* target, atomic_val_t value)
{
    atomic_val_t previous = *target;
    *target = value;
    return previous;
}
