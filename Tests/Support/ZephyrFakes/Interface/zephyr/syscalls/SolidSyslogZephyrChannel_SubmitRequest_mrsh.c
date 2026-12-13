/* A test stand-in for the unmarshalling file Zephyr's build generates for the
 * system call, which the file holding its verification function includes.
 * The trap lands here. A verification function that oopses does not return,
 * so the oops comes back to this frame and the implementation is not reached. */
#include <setjmp.h>
#include <stddef.h>

#include "ZephyrUserModeFake.h"

void ZephyrUserModeFake_SubmitRequestTrap(size_t index, const struct SolidSyslogRequest* request)
{
    /* NOLINTNEXTLINE(cert-err52-cpp) -- C, where setjmp is the only way back from a call that does not return */
    if (setjmp(*ZephyrUserModeFake_TrapFrame()) == 0)
    {
        z_vrfy_SolidSyslogZephyrChannel_SubmitRequest(index, request);
    }
}
