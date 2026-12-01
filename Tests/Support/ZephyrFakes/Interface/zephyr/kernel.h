/* A test stand-in for Zephyr's <zephyr/kernel.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_KERNEL_H_
#define ZEPHYR_FAKES_ZEPHYR_KERNEL_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    int64_t k_uptime_get(void);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_KERNEL_H_ */
