#include "ZephyrKernelFake.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/kernel.h>

static int64_t kernelFakeUptimeMilliseconds;
static unsigned kernelFakeJoinCount;
static const struct k_thread* kernelFakeJoined;
static k_ticks_t kernelFakeJoinTicks;
static void (*kernelFakeJoinHook)(void);

void ZephyrKernelFake_Reset(void)
{
    kernelFakeUptimeMilliseconds = 0;
    kernelFakeJoinCount = 0;
    kernelFakeJoined = NULL;
    kernelFakeJoinTicks = 0;
    kernelFakeJoinHook = NULL;
}

void ZephyrKernelFake_SetUptimeMilliseconds(int64_t milliseconds)
{
    kernelFakeUptimeMilliseconds = milliseconds;
}

int64_t k_uptime_get(void)
{
    return kernelFakeUptimeMilliseconds;
}

unsigned ZephyrKernelFake_JoinCallCount(void)
{
    return kernelFakeJoinCount;
}

const struct k_thread* ZephyrKernelFake_LastJoined(void)
{
    return kernelFakeJoined;
}

bool ZephyrKernelFake_LastJoinWaitedForever(void)
{
    return kernelFakeJoinTicks == K_TICKS_FOREVER;
}

void ZephyrKernelFake_SetJoinHook(void (*hook)(void))
{
    kernelFakeJoinHook = hook;
}

int k_thread_join(struct k_thread* thread, k_timeout_t timeout)
{
    kernelFakeJoinCount++;
    kernelFakeJoined = thread;
    kernelFakeJoinTicks = timeout.ticks;
    if (kernelFakeJoinHook != NULL)
    {
        kernelFakeJoinHook();
    }
    return 0;
}
