/* A test stand-in for Zephyr's <zephyr/toolchain.h>: the system call marker,
 * which Zephyr spells as it does a function its generated header defines. */
#ifndef ZEPHYR_FAKES_ZEPHYR_TOOLCHAIN_H_
#define ZEPHYR_FAKES_ZEPHYR_TOOLCHAIN_H_

// NOLINTNEXTLINE(bugprone-reserved-identifier) -- Zephyr's name
#define __syscall static inline

#endif /* ZEPHYR_FAKES_ZEPHYR_TOOLCHAIN_H_ */
