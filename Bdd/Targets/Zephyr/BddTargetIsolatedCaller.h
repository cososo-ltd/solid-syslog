#ifndef BDD_TARGET_ISOLATED_CALLER_H
#define BDD_TARGET_ISOLATED_CALLER_H

#include <stdbool.h>

struct SolidSyslog;
struct SolidSyslogMessage;

/* A caller the kernel keeps apart from the logger: a thread in user mode, in
 * a memory domain that holds the channel and what the caller owns and nothing
 * of the logger's. `set isolated <request>` runs one, start to finish, with a
 * channel to the logger made for it:
 *
 *   send         logs the message
 *   send-custom  logs it with a structured-data element of the caller's own
 *   bad-memory   asks for a record whose text is memory the caller cannot read
 *
 * Each prints `[isolated] returned`, or `[isolated] ended by the kernel:` and
 * the reason the kernel gave.
 * Answers false for a request it does not know, and for one a build cannot
 * meet. */
bool BddTargetIsolatedCaller_Run(
    struct SolidSyslog* logger,
    const struct SolidSyslogMessage* message,
    const char* request
);

/* Asked of a fatal error, on the thread at fault: true where that thread is
 * the isolated caller, which the kernel then ends, so that the caller is all
 * a refused request costs. The reason must outlive the caller. */
bool BddTargetIsolatedCaller_IsAtFault(const char* reason);

#endif /* BDD_TARGET_ISOLATED_CALLER_H */
