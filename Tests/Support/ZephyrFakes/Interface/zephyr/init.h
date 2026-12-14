/* A test stand-in for Zephyr's <zephyr/init.h>.
 *
 * Zephyr runs a SYS_INIT function before main. The stand-in gives it a name
 * a test can call: ZephyrInitFake_RunAPPLICATION for the APPLICATION level.
 * One function for each level is all a test executable may hold.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_INIT_H_
#define ZEPHYR_FAKES_ZEPHYR_INIT_H_

/* The last line is a declaration, to take the semicolon the caller writes. */
#define SYS_INIT(function, level, priority) \
    int ZephyrInitFake_Run##level(void);    \
    int ZephyrInitFake_Run##level(void)     \
    {                                       \
        return function();                  \
    }                                       \
    int ZephyrInitFake_Run##level(void)

#endif /* ZEPHYR_FAKES_ZEPHYR_INIT_H_ */
