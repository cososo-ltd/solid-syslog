#ifndef ZEPHYRLOGGERAPPLICATIONFAKE_H
#define ZEPHYRLOGGERAPPLICATIONFAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "SolidSyslogCaptureState.h"
#include "SolidSyslogExternC.h"
#include "SolidSyslogZephyrLoggerApplication.h"

SOLIDSYSLOG_EXTERN_C_BEGIN

    /* The application the Kconfig-wired logger asks. It defines the functions
     * the logger finds by name at link, and answers what a test has it decide. */

    /* An application that has decided nothing: no host, no port, no peer name
     * and Kconfig's transport. */
    void ZephyrLoggerApplicationFake_Reset(void);

    /* Each changes one thing the application decides and advances its version. */
    void ZephyrLoggerApplicationFake_SetHost(const char* host);
    void ZephyrLoggerApplicationFake_SetPort(uint16_t port);
    void ZephyrLoggerApplicationFake_SetTransport(enum SolidSyslogZephyrLoggerTransport transport);
    void ZephyrLoggerApplicationFake_SetTlsPeerName(const char* name);

    /* Every byte of the field is written, with no terminator among them. */
    void ZephyrLoggerApplicationFake_FillHost(char byte);
    void ZephyrLoggerApplicationFake_FillTlsPeerName(char byte);

    /* Changes the host and leaves the version where it was. */
    void ZephyrLoggerApplicationFake_SetHostAtTheSameVersion(const char* host);

    /* The collector as the logger last handed it over, before the application wrote to it. */
    const struct SolidSyslogZephyrLoggerCollector* ZephyrLoggerApplicationFake_CollectorAsGiven(void);
    unsigned ZephyrLoggerApplicationFake_GetCollectorCallCount(void);
    unsigned ZephyrLoggerApplicationFake_GetCollectorVersionCallCount(void);

    /* What the application answers for the capture state, in a suite whose
     * logger asks. It stays as set, so a suite sets it before each test. */
    void ZephyrLoggerApplicationFake_SetCaptureState(enum SolidSyslogCaptureState state);

    /* What the application answers for the store, in a suite whose logger
     * asks. It stays as set, so a suite sets it before each test. */
    void ZephyrLoggerApplicationFake_SetStoreReady(bool isReady);

SOLIDSYSLOG_EXTERN_C_END

#endif /* ZEPHYRLOGGERAPPLICATIONFAKE_H */
