/* Includes the logger's sources to reach the handles they keep, which nothing
 * on a device ever releases. */
// NOLINTBEGIN(bugprone-suspicious-include) -- whitebox helper
#include "SolidSyslogZephyrLogger.c"
#include "SolidSyslogZephyrLoggerChannel.c"
#include "SolidSyslogZephyrLoggerScratch_Shared.c"
#include "SolidSyslogZephyrLoggerTcp.c"
#include "SolidSyslogZephyrLoggerThread.c"
#include "SolidSyslogZephyrLoggerUdp.c"
// NOLINTEND(bugprone-suspicious-include)

#include "SolidSyslogOriginSd.h"
#include "SolidSyslogTimeQualitySd.h"
#include "SolidSyslogZephyrLoggerTestHelper.h"

void ZephyrLoggerTestHelper_Init(void)
{
    (void) ZephyrInitFake_RunAPPLICATION();
}

void ZephyrLoggerTestHelper_Teardown(void)
{
    SolidSyslogZephyrLogger_SetHost(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_HOST);
    SolidSyslogZephyrChannel_Destroy(ZephyrLoggerChannel_Instance);
    SolidSyslog_Destroy(ZephyrLogger_Instance);
    SolidSyslogSharedScratch_Destroy(ZephyrLoggerScratch_Instance);
    SolidSyslogZephyrMutex_Destroy(ZephyrLoggerScratch_Mutex);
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
    SolidSyslogZephyrLogger_SelectTransport(SOLIDSYSLOG_ZEPHYR_LOGGER_UDP);
    SolidSyslogSwitchingSender_Destroy(ZephyrLogger_Sender);
    SolidSyslogStreamSender_Destroy(ZephyrLoggerTcp_Sender);
    SolidSyslogZephyrStream_Destroy(ZephyrLoggerTcp_Stream);
    SolidSyslogZephyrAddress_Destroy(ZephyrLoggerTcp_Address);
    SolidSyslogUdpSender_Destroy(ZephyrLoggerUdp_Sender);
    SolidSyslogZephyrDatagram_Destroy(ZephyrLoggerUdp_Datagram);
    SolidSyslogZephyrAddress_Destroy(ZephyrLoggerUdp_Address);
    SolidSyslogZephyrResolver_Destroy(ZephyrLogger_Resolver);
    SolidSyslogZephyrSignalBuffer_Destroy(ZephyrLogger_Buffer);
    SolidSyslogCircularBuffer_Destroy(ZephyrLogger_RingBuffer);
    SolidSyslogZephyrMutex_Destroy(ZephyrLogger_Mutex);
}
