/* Includes the logger's source to reach the handles it keeps, which nothing
 * on a device ever releases. */
#include "SolidSyslogZephyrLogger.c" // NOLINT(bugprone-suspicious-include) -- whitebox helper

#include "SolidSyslogZephyrLoggerTestHelper.h"

void ZephyrLoggerTestHelper_Init(void)
{
    (void) ZephyrInitFake_RunAPPLICATION();
}

void ZephyrLoggerTestHelper_Teardown(void)
{
    SolidSyslog_Destroy(ZephyrLogger_Instance);
    SolidSyslogMetaSd_Destroy(ZephyrLogger_Sd[0]);
    SolidSyslogZephyrAtomicCounter_Destroy(ZephyrLogger_Counter);
    SolidSyslogUdpSender_Destroy(ZephyrLogger_Sender);
    SolidSyslogZephyrDatagram_Destroy(ZephyrLogger_Datagram);
    SolidSyslogZephyrAddress_Destroy(ZephyrLogger_Address);
    SolidSyslogZephyrResolver_Destroy(ZephyrLogger_Resolver);
    SolidSyslogCircularBuffer_Destroy(ZephyrLogger_Buffer);
    SolidSyslogZephyrMutex_Destroy(ZephyrLogger_Mutex);
}
