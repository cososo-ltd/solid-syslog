#ifndef ZEPHYRFSFAKE_H
#define ZEPHYRFSFAKE_H

#include <stddef.h>

#include "SolidSyslogExternC.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /** A stand-in for Zephyr's filesystem layer holding one file. As Zephyr
     *  does, fs_open answers -EBUSY for a handle that is already open, a call
     *  on a handle that is not open answers -EBADF, and a close that fails
     *  leaves the handle open. Each Set...Result gives the answer of every
     *  later call of that function; zero is success. */
    void ZephyrFsFake_Reset(void);

    unsigned ZephyrFsFake_OpenCallCount(void);
    const char* ZephyrFsFake_LastOpenPath(void);
    int ZephyrFsFake_LastOpenFlags(void);
    void ZephyrFsFake_SetOpenResult(int result);

    unsigned ZephyrFsFake_CloseCallCount(void);
    void ZephyrFsFake_SetCloseResult(int result);

    /** What the file holds. A read copies from its start, and a seek to the
     *  end lands at its length. */
    void ZephyrFsFake_SetContent(const void* bytes, size_t count);
    void ZephyrFsFake_SetReadResult(int result);

    unsigned ZephyrFsFake_WriteCallCount(void);
    const void* ZephyrFsFake_LastWriteBytes(void);
    size_t ZephyrFsFake_LastWriteCount(void);
    /** A negative code, or how many bytes a write takes, for one that takes
     *  fewer than it was given. */
    void ZephyrFsFake_SetWriteResult(int result);

    unsigned ZephyrFsFake_SyncCallCount(void);
    void ZephyrFsFake_SetSyncResult(int result);

    unsigned ZephyrFsFake_SeekCallCount(void);
    long ZephyrFsFake_LastSeekOffset(void);
    int ZephyrFsFake_LastSeekWhence(void);
    void ZephyrFsFake_SetSeekResult(int result);
    void ZephyrFsFake_SetTellResult(int result);

    unsigned ZephyrFsFake_TruncateCallCount(void);
    long ZephyrFsFake_LastTruncateLength(void);
    void ZephyrFsFake_SetTruncateResult(int result);

    const char* ZephyrFsFake_LastStatPath(void);
    void ZephyrFsFake_SetStatResult(int result);

    const char* ZephyrFsFake_LastUnlinkPath(void);
    void ZephyrFsFake_SetUnlinkResult(int result);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRFSFAKE_H */
