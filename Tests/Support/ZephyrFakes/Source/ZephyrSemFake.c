#include "ZephyrSemFake.h"

#include <stddef.h>

#include <zephyr/kernel.h>

static unsigned semFakeGiveCount;
static const struct k_sem* semFakeGiven;

void ZephyrSemFake_Reset(void)
{
    semFakeGiveCount = 0;
    semFakeGiven = NULL;
}

unsigned ZephyrSemFake_GiveCallCount(void)
{
    return semFakeGiveCount;
}

const struct k_sem* ZephyrSemFake_LastGiven(void)
{
    return semFakeGiven;
}

void k_sem_give(struct k_sem* sem)
{
    semFakeGiveCount++;
    semFakeGiven = sem;
}
