#ifndef ZEPHYRUSERMODEFAKE_H
#define ZEPHYRUSERMODEFAKE_H

#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    void ZephyrUserModeFake_Reset(void);

    /** From here the thread is in user mode: a system call traps, and its
     *  verification function runs. Reset returns it to supervisor mode. */
    void ZephyrUserModeFake_EnterUserMode(void);
    bool ZephyrUserModeFake_IsUserMode(void);

    /** The next k_usermode_from_copy fails, as it does for memory the caller
     *  cannot read. */
    void ZephyrUserModeFake_FailNextCopy(void);

    /** Each k_usermode_from_copy zeroes its source once it has copied it,
     *  as a caller changing the request under the call would. */
    void ZephyrUserModeFake_OverwriteSourceAfterCopy(void);
    unsigned ZephyrUserModeFake_CopyCallCount(void);
    const void* ZephyrUserModeFake_LastCopySource(void);
    size_t ZephyrUserModeFake_LastCopySize(void);

    /** The caller may not read memory that starts at @p address. */
    void ZephyrUserModeFake_DenyReadAt(const void* address);
    unsigned ZephyrUserModeFake_ReadCheckCallCount(void);
    /** Whether a check was made of exactly this range. */
    bool ZephyrUserModeFake_ReadWasChecked(const void* address, size_t size);

    unsigned ZephyrUserModeFake_OopsCallCount(void);

    /** Where an oops returns to: the stand-in for the unmarshalling file sets
     *  it on the way into a verification function. */
    jmp_buf* ZephyrUserModeFake_TrapFrame(void);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRUSERMODEFAKE_H */
