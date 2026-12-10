/* A test stand-in for Zephyr's <zephyr/internal/syscall_handler.h>: what a
 * system call's verification function uses. ZephyrUserModeFake answers. */
#ifndef ZEPHYR_FAKES_ZEPHYR_INTERNAL_SYSCALL_HANDLER_H_
#define ZEPHYR_FAKES_ZEPHYR_INTERNAL_SYSCALL_HANDLER_H_

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

    int k_usermode_from_copy(void* dst, const void* src, size_t size);

    /* True when the calling thread may not read the range, as Zephyr's is. */
    bool ZephyrUserModeFake_MemoryReadDenied(const void* address, size_t size);

    /* Does not return to its caller when the condition holds, as Zephyr's does
     * not. A function and not a branch in the macro, which would leave a line
     * holding only K_OOPS with branch coverage and no line coverage. */
    void ZephyrUserModeFake_OopsIf(bool isFault);

#define K_SYSCALL_MEMORY_READ(ptr, size) ZephyrUserModeFake_MemoryReadDenied((ptr), (size))

#define K_OOPS(expr) ZephyrUserModeFake_OopsIf(expr)

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_INTERNAL_SYSCALL_HANDLER_H_ */
