#include "BddTargetStoreReady.h"

#include <stdbool.h>
#include <string.h>

/* Written by the prompt's task, read by the Service task. */
static volatile bool notReady;

void BddTargetStoreReady_Reset(void)
{
    notReady = false;
}

bool BddTargetStoreReady_SetByName(const char* name, const char* value)
{
    bool applied = false;
    if (strcmp(name, "store-ready") == 0)
    {
        applied = (strcmp(value, "no") == 0) || (strcmp(value, "yes") == 0);
        if (applied)
        {
            notReady = (strcmp(value, "no") == 0);
        }
    }
    return applied;
}

bool BddTargetStoreReady_Is(void* context)
{
    (void) context;
    return !notReady;
}
