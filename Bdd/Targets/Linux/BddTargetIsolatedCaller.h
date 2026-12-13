#ifndef BDD_TARGET_ISOLATED_CALLER_H
#define BDD_TARGET_ISOLATED_CALLER_H

#include <stdbool.h>

struct SolidSyslogPosixChannelReceiver;

/* The isolated caller: a second process, started from this program's own
 * image, that holds no logger. It logs through a SolidSyslogPosixChannel to
 * the socket this process's receiver is bound to.
 * `set isolated <request>` runs it to completion:
 *
 *   send         logs the message
 *   send-custom  logs it with a structured-data element of the caller's own
 *   flood        logs it faster than the receiver is serviced, then slowly
 *
 * Each prints `[isolated] returned` once the caller has exited and the
 * receiver has taken its request, or `[isolated] failed` and why. A flood
 * adds ` sent=` and the number of times the caller logged.
 * Returns false for an unknown request. */
bool BddTargetIsolatedCaller_Run(
    struct SolidSyslogPosixChannelReceiver* receiver,
    const char* socketPath,
    const char* request,
    int argc,
    char* argv[]
);

/* True where this process was started as the caller. firstArgument is
 * argv[1], which is NULL where the program was given no arguments. */
bool BddTargetIsolatedCaller_IsCaller(int argc, const char* firstArgument);

/* The caller's whole run: its exit status. */
int BddTargetIsolatedCaller_Main(int argc, char* argv[]);

#endif /* BDD_TARGET_ISOLATED_CALLER_H */
