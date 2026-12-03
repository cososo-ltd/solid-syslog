/* A test stand-in for Zephyr's <zephyr/sys/clock.h>.
 *
 * It supplies what the adapters under Platform/Zephyr/ call, spelt as Zephyr
 * 4.5 spells it, and depends on no SolidSyslog header. The subset can drift
 * from the real header; the Zephyr build of the BDD target compiles the same
 * adapters against the real one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_SYS_CLOCK_H_
#define ZEPHYR_FAKES_ZEPHYR_SYS_CLOCK_H_

#ifdef __cplusplus
extern "C"
{
#endif

#define SYS_CLOCK_REALTIME 1

    /* Declared and not defined, as upstream leaves it to <time.h>. */
    struct timespec;

    void sys_clock_getrtoffset(struct timespec* tp);
    int sys_clock_gettime(int clock_id, struct timespec* tp);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_SYS_CLOCK_H_ */
