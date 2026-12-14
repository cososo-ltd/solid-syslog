/* A test stand-in for Zephyr's <zephyr/kernel.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_KERNEL_H_
#define ZEPHYR_FAKES_ZEPHYR_KERNEL_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef int64_t k_ticks_t;

    typedef struct
    {
        k_ticks_t ticks;
    } k_timeout_t;

/* A macro because it is one upstream, and a compound literal because that is
 * what the adapters are handed there. */
#define K_TICKS_FOREVER ((k_ticks_t) (-1))
#define K_FOREVER ((k_timeout_t) {K_TICKS_FOREVER})
/* The stand-in counts a tick as a millisecond. */
#define K_MSEC(ms) ((k_timeout_t) {(k_ticks_t) (ms)})

    /* Zephyr's members are internal to the kernel. The stand-in needs only a
     * complete type of some size. */
    struct k_mutex
    {
        uint32_t lock_count;
    };

    struct k_sem
    {
        uint32_t count;
    };

    /* What a memory domain is given. The adapters only name one. */
    struct k_mem_partition
    {
        uintptr_t start;
        size_t size;
        uint32_t attr;
    };

    int64_t k_uptime_get(void);

    int k_mutex_init(struct k_mutex* mutex);
    int k_mutex_lock(struct k_mutex* mutex, k_timeout_t timeout);
    int k_mutex_unlock(struct k_mutex* mutex);

    struct k_thread
    {
        uint32_t id;
    };

    typedef struct k_thread* k_tid_t;

    int k_thread_join(struct k_thread* thread, k_timeout_t timeout);

    void k_sem_give(struct k_sem* sem);
    int k_sem_take(struct k_sem* sem, k_timeout_t timeout);

/* Zephyr places the semaphore in a section of its own. The stand-in needs
 * only the object. */
#define K_SEM_DEFINE(name, initial_count, count_limit) struct k_sem name = {(initial_count)}

/* Zephyr starts the thread itself. The stand-in keeps the entry point where
 * a test can reach it, and runs nothing. */
#define K_THREAD_DEFINE(name, stack_size, entry, p1, p2, p3, prio, options, delay) \
    static struct k_thread ZephyrThreadFake_Thread_##name;                             \
    const k_tid_t name = &ZephyrThreadFake_Thread_##name;                              \
    void (* const ZephyrThreadFake_Entry_##name)(void*, void*, void*) = (entry)

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_KERNEL_H_ */
