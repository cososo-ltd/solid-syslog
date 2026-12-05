# The Zephyr pack's sources, named relative to this directory and grouped by
# the class they build. Every build of the pack includes this file, so there is
# one list.
set(SOLIDSYSLOG_ZEPHYR_CLASSES
    ADDRESS
    AES_GCM_POLICY
    ATOMIC_COUNTER
    CLOCK
    DATAGRAM
    FS_FILE
    HMAC_SHA256_POLICY
    HOSTNAME
    MUTEX
    RESOLVER
    STREAM
    STREAM_TLS_REFUSAL_DETAIL
    STREAM_TLS_REFUSAL_NONE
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

set(SOLIDSYSLOG_ZEPHYR_MUTEX_SOURCES
    SolidSyslogZephyrMutex.c
    SolidSyslogZephyrMutexStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_RESOLVER_SOURCES
    SolidSyslogZephyrResolver.c
    SolidSyslogZephyrResolverStatic.c
)

set(SOLIDSYSLOG_ZEPHYR_STREAM_SOURCES
    SolidSyslogZephyrStream.c
    SolidSyslogZephyrStreamStatic.c
)

# A build has one of these two, which define the same functions.
set(SOLIDSYSLOG_ZEPHYR_STREAM_TLS_REFUSAL_DETAIL_SOURCES
    SolidSyslogZephyrTlsRefusalDetail.c
)

set(SOLIDSYSLOG_ZEPHYR_STREAM_TLS_REFUSAL_NONE_SOURCES
    SolidSyslogZephyrTlsRefusalNone.c
)

set(SOLIDSYSLOG_ZEPHYR_SYS_UP_TIME_SOURCES
    SolidSyslogZephyrSysUpTime.c
)
