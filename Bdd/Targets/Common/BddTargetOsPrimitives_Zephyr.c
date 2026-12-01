/* The Zephyr implementation of the BDD-target OS seam - see
 * BddTargetOsPrimitives.h.
 *
 * Zephyr's scheduler is running before main() is, and main() is itself a
 * thread, so there is no kernel to initialise or start: the two calls that do
 * that on other kernels have nothing to do here but keep main() out of the
 * way. */
#include "BddTargetOsPrimitives.h"

#include "SolidSyslogZephyrAtomicCounter.h"
#include "SolidSyslogZephyrMutex.h"
#include "SolidSyslogZephyrSysUpTime.h"

#include <zephyr/kernel.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
    /* The interactive thread and the Service thread. */
    BDD_TARGET_THREAD_COUNT = 2,
    /* One level above idle, as the seam asks. */
    BDD_TARGET_THREAD_PRIORITY = K_LOWEST_APPLICATION_THREAD_PRIO
};

struct BddTargetSpawnedThread
{
    struct k_thread Thread;
    void (*Entry)(void* argument);
};

static struct BddTargetSpawnedThread spawned[BDD_TARGET_THREAD_COUNT];
static size_t spawnedCount;

static K_MUTEX_DEFINE(consoleLock);

/* One semaphore is enough: only the Service thread signals, and only the
 * thread tearing down waits. */
static K_SEM_DEFINE(serviceStopped, 0, 1);

static void RunEntry(void* slot, void* unused1, void* unused2);

struct SolidSyslogMutex* BddTargetOsPrimitives_CreateMutex(unsigned slot)
{
    (void) slot;
    return SolidSyslogZephyrMutex_Create();
}

void BddTargetOsPrimitives_DestroyMutex(struct SolidSyslogMutex* mutex)
{
    SolidSyslogZephyrMutex_Destroy(mutex);
}

struct SolidSyslogAtomicCounter* BddTargetOsPrimitives_CreateAtomicCounter(void)
{
    return SolidSyslogZephyrAtomicCounter_Create();
}

void BddTargetOsPrimitives_DestroyAtomicCounter(struct SolidSyslogAtomicCounter* counter)
{
    SolidSyslogZephyrAtomicCounter_Destroy(counter);
}

uint32_t BddTargetOsPrimitives_GetSysUpTime(void)
{
    return SolidSyslogZephyr_GetSysUpTime();
}

void BddTargetOsPrimitives_InitialiseOs(void)
{
}

/* A Zephyr thread needs a stack object as well as a size, so the stack is
 * taken from the kernel's dynamic thread stacks. */
bool BddTargetOsPrimitives_Spawn(void (*entry)(void* argument), const char* name, uint32_t stackBytes)
{
    bool started = false;
    if (spawnedCount < (size_t) BDD_TARGET_THREAD_COUNT)
    {
        k_thread_stack_t* stack = k_thread_stack_alloc(stackBytes, 0);
        if (stack != NULL)
        {
            struct BddTargetSpawnedThread* slot = &spawned[spawnedCount];
            spawnedCount++;
            slot->Entry = entry;
            k_tid_t thread = k_thread_create(
                &slot->Thread,
                stack,
                stackBytes,
                RunEntry,
                slot,
                NULL,
                NULL,
                BDD_TARGET_THREAD_PRIORITY,
                0,
                K_NO_WAIT
            );
            (void) k_thread_name_set(thread, name);
            started = true;
        }
    }
    return started;
}

static void RunEntry(void* slot, void* unused1, void* unused2)
{
    (void) unused1;
    (void) unused2;
    ((struct BddTargetSpawnedThread*) slot)->Entry(NULL);
}

void BddTargetOsPrimitives_StartScheduler(void)
{
    for (;;)
    {
        (void) k_sleep(K_FOREVER);
    }
}

BddTargetThread BddTargetOsPrimitives_CurrentThread(void)
{
    return (BddTargetThread) k_current_get();
}

void BddTargetOsPrimitives_ExitThread(void)
{
    k_thread_abort(k_current_get());
    for (;;)
    {
    }
}

uint32_t BddTargetOsPrimitives_StackHeadroomBytes(BddTargetThread thread)
{
    size_t unused = 0U;
    if (thread != NULL)
    {
        (void) k_thread_stack_space_get((const struct k_thread*) thread, &unused);
    }
    return (uint32_t) unused;
}

void BddTargetOsPrimitives_Notify(BddTargetThread thread)
{
    (void) thread;
    k_sem_give(&serviceStopped);
}

bool BddTargetOsPrimitives_WaitForNotify(uint32_t timeoutMilliseconds)
{
    return k_sem_take(&serviceStopped, K_MSEC(timeoutMilliseconds)) == 0;
}

void BddTargetOsPrimitives_Sleep(uint32_t milliseconds)
{
    (void) k_msleep((int32_t) milliseconds);
}

void BddTargetOsPrimitives_Yield(void)
{
    k_yield();
}

void BddTargetOsPrimitives_LockConsole(void)
{
    (void) k_mutex_lock(&consoleLock, K_FOREVER);
}

void BddTargetOsPrimitives_UnlockConsole(void)
{
    (void) k_mutex_unlock(&consoleLock);
}

uint64_t BddTargetOsPrimitives_UptimeMilliseconds(void)
{
    return (uint64_t) k_uptime_get();
}
