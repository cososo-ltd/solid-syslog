/* A test stand-in for Zephyr's <zephyr/sys/atomic.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_SYS_ATOMIC_H_
#define ZEPHYR_FAKES_ZEPHYR_SYS_ATOMIC_H_

#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef long atomic_t;
    typedef atomic_t atomic_val_t;

#define ATOMIC_INIT(value) (value)

    bool atomic_cas(atomic_t* target, atomic_val_t old_value, atomic_val_t new_value);
    atomic_val_t atomic_get(const atomic_t* target);
    atomic_val_t atomic_set(atomic_t* target, atomic_val_t value);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_SYS_ATOMIC_H_ */
