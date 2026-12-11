#ifndef BDD_TARGET_ISOLATED_CALLER_H
#define BDD_TARGET_ISOLATED_CALLER_H

#include <stdbool.h>

struct SolidSyslog;
struct SolidSyslogMessage;

/* The isolated caller: a thread in user mode, in a memory domain that holds
 * the channel and the caller's own data and none of the logger's.
 * `set isolated <request>` creates a channel for it and runs it to
 * completion:
 *
 *   send         logs the message
 *   send-custom  logs it with a structured-data element of the caller's own
 *   bad-memory   asks for a record whose text is memory the caller cannot read
 *
 * Each prints `[isolated] returned`, or `[isolated] ended by the kernel:` and
 * the reason the kernel gave.
 * Returns false for an unknown request, and for one the build does not
 * support. */
bool BddTargetIsolatedCaller_Run(
    struct SolidSyslog* logger,
    const struct SolidSyslogMessage* message,
    const char* request
);

/* Called by the fatal error handler on the faulting thread. True where that
 * thread is the isolated caller, so the handler can return and have the
 * kernel end that thread alone. The reason must outlive the caller. */
bool BddTargetIsolatedCaller_IsAtFault(const char* reason);

#endif /* BDD_TARGET_ISOLATED_CALLER_H */
