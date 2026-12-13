/* Includes the logger's source to reach the handles it keeps, which nothing
 * on a device ever releases. */
#include "SolidSyslogZephyrLogger.c" // NOLINT(bugprone-suspicious-include) -- whitebox helper

#include "SolidSyslogOriginSd.h"
#include "SolidSyslogTimeQualitySd.h"
#include "SolidSyslogZephyrLoggerTestHelper.h"

void ZephyrLoggerTestHelper_Init(void)
{
    (void) ZephyrInitFake_RunAPPLICATION();
}

void ZephyrLoggerTestHelper_Teardown(void)
{
    SolidSyslogZephyrLogger_SetCaptureState(SOLIDSYSLOG_CAPTURE_ON);
    SolidSyslogZephyrLogger_SetHost(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_HOST);
    SolidSyslog_Destroy(ZephyrLogger_Instance);
    SolidSyslogMetaSd_Destroy(ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_META]);
    if (ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_TIME_QUALITY] != NULL)
    {
        SolidSyslogTimeQualitySd_Destroy(ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_TIME_QUALITY]);
    }
    if (ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_ORIGIN] != NULL)
    {
        SolidSyslogOriginSd_Destroy(ZephyrLogger_Sd[ZEPHYR_LOGGER_SD_ORIGIN]);
    }
    SolidSyslogZephyrAtomicCounter_Destroy(ZephyrLogger_Counter);
    SolidSyslogUdpSender_Destroy(ZephyrLogger_Sender);
    SolidSyslogZephyrDatagram_Destroy(ZephyrLogger_Datagram);
    SolidSyslogZephyrAddress_Destroy(ZephyrLogger_Address);
    SolidSyslogZephyrResolver_Destroy(ZephyrLogger_Resolver);
    SolidSyslogCircularBuffer_Destroy(ZephyrLogger_Buffer);
    SolidSyslogZephyrMutex_Destroy(ZephyrLogger_Mutex);
}
