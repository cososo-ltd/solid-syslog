/* A test stand-in for the header Zephyr's build generates from
 * SolidSyslogZephyrChannelSyscall.h: the body of the system call. In user
 * mode it traps, which here is a call into the stand-in for the generated
 * unmarshalling file; in supervisor mode it calls the implementation. */
#ifndef ZEPHYR_FAKES_ZEPHYR_SYSCALLS_SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H_
#define ZEPHYR_FAKES_ZEPHYR_SYSCALLS_SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H_

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

    struct SolidSyslogRequest;

    bool ZephyrUserModeFake_IsUserMode(void);
    void ZephyrUserModeFake_SubmitRequestTrap(size_t index, const struct SolidSyslogRequest* request);

    static inline void SolidSyslogZephyrChannel_SubmitRequest(size_t index, const struct SolidSyslogRequest* request)
    {
        if (ZephyrUserModeFake_IsUserMode())
        {
            ZephyrUserModeFake_SubmitRequestTrap(index, request);
        }
        else
        {
            z_impl_SolidSyslogZephyrChannel_SubmitRequest(index, request);
        }
    }

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_FAKES_ZEPHYR_SYSCALLS_SOLIDSYSLOGZEPHYRCHANNELSYSCALL_H_ */
