#include "ZephyrSemFake.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/kernel.h>

static unsigned semFakeGiveCount;
static const struct k_sem* semFakeGiven;
static unsigned semFakeTakeCount;
static const struct k_sem* semFakeTaken;
static k_ticks_t semFakeTakeTicks;

void ZephyrSemFake_Reset(void)
{
    semFakeGiveCount = 0;
    semFakeGiven = NULL;
    semFakeTakeCount = 0;
    semFakeTaken = NULL;
    semFakeTakeTicks = 0;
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

unsigned ZephyrSemFake_TakeCallCount(void)
{
    return semFakeTakeCount;
}

const struct k_sem* ZephyrSemFake_LastTaken(void)
{
    return semFakeTaken;
}

bool ZephyrSemFake_LastTakeWaitedForever(void)
{
    return semFakeTakeTicks == K_TICKS_FOREVER;
}

int64_t ZephyrSemFake_LastTakeWaitMilliseconds(void)
{
    return (int64_t) semFakeTakeTicks;
}

int k_sem_take(struct k_sem* sem, k_timeout_t timeout)
{
    semFakeTakeCount++;
    semFakeTaken = sem;
    semFakeTakeTicks = timeout.ticks;
    return 0;
}
