#include "ZephyrKernelFake.h"

#include <stdint.h>

#include <zephyr/kernel.h>

static int64_t kernelFakeUptimeMilliseconds;

void ZephyrKernelFake_Reset(void)
{
    kernelFakeUptimeMilliseconds = 0;
}

void ZephyrKernelFake_SetUptimeMilliseconds(int64_t milliseconds)
{
    kernelFakeUptimeMilliseconds = milliseconds;
}

int64_t k_uptime_get(void)
{
    return kernelFakeUptimeMilliseconds;
}
