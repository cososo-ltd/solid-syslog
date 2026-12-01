#include "ZephyrMutexFake.h"

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/kernel.h>

static unsigned mutexFakeInitCount;
static unsigned mutexFakeLockCount;
static unsigned mutexFakeUnlockCount;
static const struct k_mutex* mutexFakeInitialised;
static const struct k_mutex* mutexFakeLocked;
static const struct k_mutex* mutexFakeUnlocked;
static bool mutexFakeWaitedForever;

void ZephyrMutexFake_Reset(void)
{
    mutexFakeInitCount = 0;
    mutexFakeLockCount = 0;
    mutexFakeUnlockCount = 0;
    mutexFakeInitialised = NULL;
    mutexFakeLocked = NULL;
    mutexFakeUnlocked = NULL;
    mutexFakeWaitedForever = false;
}

unsigned ZephyrMutexFake_InitCallCount(void)
{
    return mutexFakeInitCount;
}

unsigned ZephyrMutexFake_LockCallCount(void)
{
    return mutexFakeLockCount;
}

unsigned ZephyrMutexFake_UnlockCallCount(void)
{
    return mutexFakeUnlockCount;
}

const struct k_mutex* ZephyrMutexFake_LastInitialised(void)
{
    return mutexFakeInitialised;
}

const struct k_mutex* ZephyrMutexFake_LastLocked(void)
{
    return mutexFakeLocked;
}

const struct k_mutex* ZephyrMutexFake_LastUnlocked(void)
{
    return mutexFakeUnlocked;
}

bool ZephyrMutexFake_LastLockWaitedForever(void)
{
    return mutexFakeWaitedForever;
}

int k_mutex_init(struct k_mutex* mutex)
{
    mutexFakeInitCount++;
    mutexFakeInitialised = mutex;
    return 0;
}

int k_mutex_lock(struct k_mutex* mutex, k_timeout_t timeout)
{
    mutexFakeLockCount++;
    mutexFakeLocked = mutex;
    mutexFakeWaitedForever = (timeout.ticks == K_TICKS_FOREVER);
    return 0;
}

int k_mutex_unlock(struct k_mutex* mutex)
{
    mutexFakeUnlockCount++;
    mutexFakeUnlocked = mutex;
    return 0;
}
