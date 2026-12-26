/* A test stand-in for Zephyr's <zephyr/logging/log.h>.
 *
 * Each LOG_ macro hands its level and its text to ZephyrLogFake, which keeps
 * the last line written for a test to read.
 */
#ifndef ZEPHYR_FAKES_ZEPHYR_LOGGING_LOG_H_
#define ZEPHYR_FAKES_ZEPHYR_LOGGING_LOG_H_

#include "ZephyrLogFake.h"

#define LOG_LEVEL_NONE 0
#define LOG_LEVEL_ERR 1
#define LOG_LEVEL_WRN 2
#define LOG_LEVEL_INF 3
#define LOG_LEVEL_DBG 4

/* A declaration, to take the semicolon the caller writes. */
#define LOG_MODULE_REGISTER(name, level) extern const int ZephyrLogFake_Module_##name

#define LOG_ERR(...) ZephyrLogFake_Write(LOG_LEVEL_ERR, __VA_ARGS__)
#define LOG_WRN(...) ZephyrLogFake_Write(LOG_LEVEL_WRN, __VA_ARGS__)
#define LOG_INF(...) ZephyrLogFake_Write(LOG_LEVEL_INF, __VA_ARGS__)
#define LOG_DBG(...) ZephyrLogFake_Write(LOG_LEVEL_DBG, __VA_ARGS__)

#endif /* ZEPHYR_FAKES_ZEPHYR_LOGGING_LOG_H_ */
