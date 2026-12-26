# The Zephyr pack's sources, named relative to this directory and grouped by
# the Kconfig symbol that builds them. Every build of the pack includes this
# file, so there is one list.
set(SOLIDSYSLOG_ZEPHYR_CLASSES
    ADDRESS
    AES_GCM_POLICY
    ATOMIC_COUNTER
    CHANNEL
    CLOCK
    DATAGRAM
    FS_FILE
    HMAC_SHA256_POLICY
    HOSTNAME
    LOGGER
    MUTEX
    NOR_FLASH
    RESOLVER
    SIGNAL_BUFFER
    STREAM
    STREAM_TLS_PEER_INSPECTION
    SYS_UP_TIME
)

set(SOLIDSYSLOG_ZEPHYR_ADDRESS_SOURCES
    SolidSyslogZephyrAddress.c
    SolidSyslogZephyrAddressStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_AES_GCM_POLICY_SOURCES
    SolidSyslogZephyrAesGcmPolicy.c
    SolidSyslogZephyrAesGcmPolicyStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_ATOMIC_COUNTER_SOURCES
    SolidSyslogZephyrAtomicCounter.c
    SolidSyslogZephyrAtomicCounterStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_CHANNEL_SOURCES
    SolidSyslogZephyrChannel.c
    SolidSyslogZephyrChannelStatic.c
    SolidSyslogZephyrChannelUserMode.c
)

set(SOLIDSYSLOG_ZEPHYR_CLOCK_SOURCES
    SolidSyslogZephyrClock.c
)

set(SOLIDSYSLOG_ZEPHYR_DATAGRAM_SOURCES
    SolidSyslogZephyrDatagram.c
    SolidSyslogZephyrDatagramStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_FS_FILE_SOURCES
    SolidSyslogZephyrFsFile.c
    SolidSyslogZephyrFsFileStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_HMAC_SHA256_POLICY_SOURCES
    SolidSyslogZephyrHmacSha256Policy.c
    SolidSyslogZephyrHmacSha256PolicyStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_HOSTNAME_SOURCES
    SolidSyslogZephyrHostname.c
)

# Each optional part of the logger is a pair, and each file of a pair builds
# to nothing unless Kconfig chose it.
set(SOLIDSYSLOG_ZEPHYR_LOGGER_SOURCES
    SolidSyslogZephyrLogger.c
    SolidSyslogZephyrLoggerCapture_Always.c
    SolidSyslogZephyrLoggerCapture_Asked.c
    SolidSyslogZephyrLoggerChannel.c
    SolidSyslogZephyrLoggerChannel_None.c
    SolidSyslogZephyrLoggerErrorHandler_Application.c
    SolidSyslogZephyrLoggerErrorHandler_Log.c
    SolidSyslogZephyrLoggerErrorHandler_None.c
    SolidSyslogZephyrLoggerErrorsName.c
    SolidSyslogZephyrLoggerOrigin.c
    SolidSyslogZephyrLoggerOrigin_None.c
    SolidSyslogZephyrLoggerScratch_Shared.c
    SolidSyslogZephyrLoggerScratch_Stack.c
    SolidSyslogZephyrLoggerStore.c
    SolidSyslogZephyrLoggerStoreDevice_Files.c
    SolidSyslogZephyrLoggerStoreDevice_Flash.c
    SolidSyslogZephyrLoggerStorePolicy_AesGcm.c
    SolidSyslogZephyrLoggerStorePolicy_HmacSha256.c
    SolidSyslogZephyrLoggerStorePolicy_None.c
    SolidSyslogZephyrLoggerStoreReadiness_Always.c
    SolidSyslogZephyrLoggerStoreReadiness_Asked.c
    SolidSyslogZephyrLoggerStore_None.c
    SolidSyslogZephyrLoggerStructuredData_Asked.c
    SolidSyslogZephyrLoggerStructuredData_None.c
    SolidSyslogZephyrLoggerTcp.c
    SolidSyslogZephyrLoggerTcp_None.c
    SolidSyslogZephyrLoggerThread.c
    SolidSyslogZephyrLoggerThread_None.c
    SolidSyslogZephyrLoggerTimeQuality.c
    SolidSyslogZephyrLoggerTimeQuality_None.c
    SolidSyslogZephyrLoggerTls.c
    SolidSyslogZephyrLoggerTls_None.c
    SolidSyslogZephyrLoggerUdp.c
    SolidSyslogZephyrLoggerUdp_None.c
)

set(SOLIDSYSLOG_ZEPHYR_MUTEX_SOURCES
    SolidSyslogZephyrMutex.c
    SolidSyslogZephyrMutexStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_NOR_FLASH_SOURCES
    SolidSyslogZephyrNorFlash.c
    SolidSyslogZephyrNorFlashErrorsName.c
    SolidSyslogZephyrNorFlashReadback_Assumed.c
    SolidSyslogZephyrNorFlashReadback_Reported.c
    SolidSyslogZephyrNorFlashStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_RESOLVER_SOURCES
    SolidSyslogZephyrResolver.c
    SolidSyslogZephyrResolverStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER_SOURCES
    SolidSyslogZephyrSignalBuffer.c
    SolidSyslogZephyrSignalBufferErrorsName.c
    SolidSyslogZephyrSignalBufferStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_STREAM_SOURCES
    SolidSyslogZephyrStream.c
    SolidSyslogZephyrStreamStatic.c
    SolidSyslogZephyrTlsPeerInspection_Callback.c
    SolidSyslogZephyrTlsPeerInspection_None.c
)

# The constructor that takes fingerprints, so that a build which cannot check
# one does not link a call to it.
set(SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION_SOURCES
    SolidSyslogZephyrStreamPinned.c
)

set(SOLIDSYSLOG_ZEPHYR_SYS_UP_TIME_SOURCES
    SolidSyslogZephyrSysUpTime.c
)
