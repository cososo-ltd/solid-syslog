/* A test stand-in for Zephyr's <zephyr/sys/util_macro.h>.
 *
 * IS_ENABLED answers 1 for a macro defined as 1 and 0 for one that is not
 * defined, as an expression and with no conditional compilation. The
 * expansion is Zephyr's own trick: a macro defined as 1 pastes to a name that
 * expands to two arguments, and anything else to one.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_SYS_UTIL_MACRO_H_
#define ZEPHYR_FAKES_ZEPHYR_SYS_UTIL_MACRO_H_

#define IS_ENABLED(config_macro) Z_IS_ENABLED1(config_macro)
#define Z_IS_ENABLED1(config_macro) Z_IS_ENABLED2(_XXXX##config_macro)
#define _XXXX1 _YYYY,
#define Z_IS_ENABLED2(one_or_two_args) Z_IS_ENABLED3(one_or_two_args 1, 0)
#define Z_IS_ENABLED3(ignore_this, val, ...) val

#endif /* ZEPHYR_FAKES_ZEPHYR_SYS_UTIL_MACRO_H_ */
