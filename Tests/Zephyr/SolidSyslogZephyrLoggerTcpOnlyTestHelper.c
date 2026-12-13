/* As SolidSyslogZephyrLoggerTestHelper.c, for the build with TCP alone. */
// NOLINTBEGIN(bugprone-suspicious-include) -- whitebox helper
#include "SolidSyslogZephyrLogger.c"
#include "SolidSyslogZephyrLoggerTcp.c"
// NOLINTEND(bugprone-suspicious-include)

#include "SolidSyslogZephyrLoggerTestHelper.h"

void ZephyrLoggerTestHelper_Init(void)
{
    (void) ZephyrInitFake_RunAPPLICATION();
}

void ZephyrLoggerTestHelper_Teardown(void)
{
    SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_UNDECIDED);
    SolidSyslogZephyrLogger_SetHost(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_HOST);
    SolidSyslog_Destroy(ZephyrLogger_Instance);
    SolidSyslogMetaSd_Destroy(ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_META]);
    SolidSyslogZephyrAtomicCounter_Destroy(ZephyrLogger_Counter);
    SolidSyslogStreamSender_Destroy(ZephyrLoggerTcp_Sender);
    SolidSyslogZephyrStream_Destroy(ZephyrLoggerTcp_Stream);
    SolidSyslogZephyrAddress_Destroy(ZephyrLoggerTcp_Address);
    SolidSyslogZephyrResolver_Destroy(ZephyrLogger_Resolver);
    SolidSyslogCircularBuffer_Destroy(ZephyrLogger_Buffer);
    SolidSyslogZephyrMutex_Destroy(ZephyrLogger_Mutex);
}
