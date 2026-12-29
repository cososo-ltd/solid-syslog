# Tests/Zephyr - host-side unit tests for the Zephyr adapters under
# Platform/Zephyr/Source/. Each test executable recompiles the adapter source
# under test against Tests/Support/ZephyrFakes and links against the fakes.
#
# There is no upstream guard: the fakes supply Zephyr's headers themselves, so
# there is no tree to be missing.

set(ZEPHYR_SOURCE ${CMAKE_SOURCE_DIR}/Platform/Zephyr/Source)
set(ZEPHYR_FAKES ${CMAKE_SOURCE_DIR}/Tests/Support/ZephyrFakes/Source)

function(zephyr_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 TEST "" "" "SOURCES;LIBRARIES;INCLUDES")

    add_executable(${name}
        ${TEST_SOURCES}
        ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
    )

    target_link_libraries(${name} PRIVATE
        ${PROJECT_NAME}
        ${TEST_LIBRARIES}
        CppUTest
        CppUTestExt
    )

    target_include_directories(${name} PRIVATE
        ${CMAKE_SOURCE_DIR}/Tests/Support/ZephyrFakes/Interface
        ${CMAKE_SOURCE_DIR}/Platform/Zephyr/Interface
        ${ZEPHYR_SOURCE}
        ${CMAKE_SOURCE_DIR}/Core/Interface
        ${CMAKE_SOURCE_DIR}/Core/Source
        ${CMAKE_SOURCE_DIR}/Tests/Support
        ${TEST_INCLUDES}
    )

    solidsyslog_add_test(${name})
endfunction()

zephyr_add_test(SolidSyslogZephyrSysUpTimeTest
    SOURCES
        SolidSyslogZephyrSysUpTimeTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrSysUpTime.c
        ${ZEPHYR_FAKES}/ZephyrKernelFake.c
)

# The clock breaks the time down with gmtime_r, which Zephyr's C library has
# and Microsoft's does not, so the suite is not built there.
if(NOT MSVC)
    zephyr_add_test(SolidSyslogZephyrClockTest
        SOURCES
            SolidSyslogZephyrClockTest.cpp
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrClock.c
            ${ZEPHYR_FAKES}/ZephyrClockFake.c
    )
endif()

zephyr_add_test(SolidSyslogZephyrHostnameTest
    SOURCES
        SolidSyslogZephyrHostnameTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrHostname.c
        ${ZEPHYR_FAKES}/ZephyrHostnameFake.c
)

zephyr_add_test(SolidSyslogZephyrMutexTest
    SOURCES
        SolidSyslogZephyrMutexTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutex.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutexStatic.c
        ${ZEPHYR_FAKES}/ZephyrMutexFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

zephyr_add_test(SolidSyslogZephyrSignalBufferTest
    SOURCES
        SolidSyslogZephyrSignalBufferTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBuffer.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBufferErrorsName.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBufferStatic.c
        ${ZEPHYR_FAKES}/ZephyrSemFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

# The logger takes its timestamps from the pack's clock, which Microsoft's C
# library cannot build, so its suites are not built there either.
if(NOT MSVC)
    # The logger the pack wires from Kconfig, over the pack's own classes and
    # the fakes beneath them.
    zephyr_add_test(SolidSyslogZephyrLoggerTest
        SOURCES
            SolidSyslogZephyrLoggerTest.cpp
            ZephyrLoggerApplicationFake.c
            ZephyrLoggerApplicationCaptureFake.c
            ZephyrLoggerApplicationSdFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLogger.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStructuredData_Asked.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorHandler_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerCapture_Asked.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreReadiness_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerChannel.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerScratch_Shared.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStore_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTcp.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTls.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerThread.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerUdp.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrChannel.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrChannelStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrChannelUserMode.c
            ${ZEPHYR_FAKES}/ZephyrUserModeFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBuffer.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBufferErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBufferStatic.c
            ${ZEPHYR_FAKES}/ZephyrSemFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagram.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagramStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutex.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutexStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolver.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolverStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounter.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounterStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrClock.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHostname.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerOrigin.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTimeQuality.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrStream.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrStreamStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSysUpTime.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrTlsPeerInspection_None.c
            ${ZEPHYR_FAKES}/ZephyrAtomicFake.c
            ${ZEPHYR_FAKES}/ZephyrClockFake.c
            ${ZEPHYR_FAKES}/ZephyrKernelFake.c
            ${ZEPHYR_FAKES}/ZephyrHostnameFake.c
            ${ZEPHYR_FAKES}/ZephyrMutexFake.c
            ${ZEPHYR_FAKES}/ZephyrNetIfFake.c
            ${ZEPHYR_FAKES}/ZephyrSocketFake.c
            ${CMAKE_SOURCE_DIR}/Tests/Support/SyslogFieldParser.cpp
        LIBRARIES
            ConfigLockFake
            ErrorHandlerFake
    )
    # What the application's Kconfig would say. The port is not 514, whose two
    # bytes are the same in either order.
    target_compile_definitions(SolidSyslogZephyrLoggerTest PRIVATE
        # The application adds two elements of its own to every record.
        CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT=2
        CONFIG_USERSPACE=1
        CONFIG_SOLIDSYSLOG_LOGGER_UDP=1
        CONFIG_SOLIDSYSLOG_LOGGER_TCP=1
        CONFIG_SOLIDSYSLOG_LOGGER_ORIGIN=1
        CONFIG_SOLIDSYSLOG_LOGGER_TIME_QUALITY=1
        CONFIG_SOLIDSYSLOG_LOGGER_THREAD=1
        CONFIG_SOLIDSYSLOG_LOGGER_CHANNEL=1
        CONFIG_SOLIDSYSLOG_LOGGER_SCRATCH_SHARED=1
        CONFIG_SOLIDSYSLOG_LOGGER_ASKS_CAPTURE_STATE=1
        CONFIG_SOLIDSYSLOG_LOGGER_INIT_PRIORITY=90
        CONFIG_SOLIDSYSLOG_LOGGER_THREAD_STACK_SIZE=2048
        CONFIG_SOLIDSYSLOG_LOGGER_THREAD_PRIORITY=7
        CONFIG_SOLIDSYSLOG_LOGGER_UDP_PORT=6514
        CONFIG_SOLIDSYSLOG_LOGGER_TCP_PORT=6601
        # Mutual TLS, to a peer Kconfig names.
        CONFIG_SOLIDSYSLOG_LOGGER_TLS=1
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PORT=6515
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_TRUST_TAG=41
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_CLIENT_TAG=42
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_TAG_COUNT=2
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PEER_NAME="syslog.example"
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PEER_NAME_CHECK=1
        CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT=0
        CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME="pump-controller"
        CONFIG_SOLIDSYSLOG_LOGGER_BUFFER_MESSAGES=3
        CONFIG_SOLIDSYSLOG_LOGGER_ORIGIN_SOFTWARE="pump"
        CONFIG_SOLIDSYSLOG_LOGGER_ORIGIN_SW_VERSION=""
        CONFIG_SOLIDSYSLOG_LOGGER_ORIGIN_ENTERPRISE_ID="32473"
        # Newest, which the default does not give.
        CONFIG_SOLIDSYSLOG_LOGGER_DISCARD_POLICY=1
        # One for the buffer and one for the shared scratch.
        SOLIDSYSLOG_MUTEX_POOL_SIZE=2U
    )

    # The handler that writes SolidSyslog's faults to Zephyr's log, by itself.
    zephyr_add_test(SolidSyslogZephyrLoggerErrorHandlerLogTest
        SOURCES
            SolidSyslogZephyrLoggerErrorHandlerLogTest.cpp
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorHandler_Log.c
            ${ZEPHYR_FAKES}/ZephyrLogFake.c
    )
    target_compile_definitions(SolidSyslogZephyrLoggerErrorHandlerLogTest PRIVATE
        CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_LOG=1
        CONFIG_SOLIDSYSLOG_LOGGER_LOG_LEVEL=3
    )

    # The same logger as a different Kconfig would build it: TCP alone, neither
    # optional element, an application that starts with no collector and
    # capture undecided, and Halt.
    zephyr_add_test(SolidSyslogZephyrLoggerTcpOnlyTest
        SOURCES
            SolidSyslogZephyrLoggerTcpOnlyTest.cpp
            ZephyrLoggerApplicationFake.c
            ZephyrLoggerApplicationCaptureFake.c
            ZephyrLoggerApplicationErrorFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLogger.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStructuredData_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorHandler_Application.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerCapture_Asked.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreReadiness_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTcp.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTls_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerScratch_Stack.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerChannel_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStore_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerThread_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounter.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounterStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrClock.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHostname.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerOrigin_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTimeQuality_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerUdp_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutex.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutexStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolver.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolverStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrStream.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrStreamStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSysUpTime.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrTlsPeerInspection_None.c
            ${ZEPHYR_FAKES}/ZephyrAtomicFake.c
            ${ZEPHYR_FAKES}/ZephyrClockFake.c
            ${ZEPHYR_FAKES}/ZephyrHostnameFake.c
            ${ZEPHYR_FAKES}/ZephyrKernelFake.c
            ${ZEPHYR_FAKES}/ZephyrMutexFake.c
            ${ZEPHYR_FAKES}/ZephyrNetIfFake.c
            ${ZEPHYR_FAKES}/ZephyrSocketFake.c
            ${CMAKE_SOURCE_DIR}/Tests/Support/SyslogFieldParser.cpp
        LIBRARIES
            ConfigLockFake
            ErrorHandlerFake
    )
    target_compile_definitions(SolidSyslogZephyrLoggerTcpOnlyTest PRIVATE
        CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT=0
        CONFIG_SOLIDSYSLOG_LOGGER_TCP=1
        CONFIG_SOLIDSYSLOG_LOGGER_INIT_PRIORITY=90
        CONFIG_SOLIDSYSLOG_LOGGER_TCP_PORT=6601
        CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT=1
        CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME=""
        CONFIG_SOLIDSYSLOG_LOGGER_BUFFER_MESSAGES=3
        # Halt.
        CONFIG_SOLIDSYSLOG_LOGGER_DISCARD_POLICY=2
        CONFIG_SOLIDSYSLOG_LOGGER_ASKS_CAPTURE_STATE=1
        # The one suite whose logger gives its faults to the application.
        CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_APPLICATION=1
    )
    # The same logger sending over TLS alone: the trust anchors' tag and no
    # client's, and the peer named by the collector's host.
    zephyr_add_test(SolidSyslogZephyrLoggerTlsOnlyTest
        SOURCES
            SolidSyslogZephyrLoggerTlsOnlyTest.cpp
            ZephyrLoggerApplicationFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLogger.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStructuredData_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorHandler_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerCapture_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreReadiness_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTls.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTcp_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerScratch_Stack.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerChannel_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStore_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerThread_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounter.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounterStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrClock.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHostname.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerOrigin_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTimeQuality_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerUdp_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutex.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutexStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolver.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolverStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrStream.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrStreamStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSysUpTime.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrTlsPeerInspection_None.c
            ${ZEPHYR_FAKES}/ZephyrAtomicFake.c
            ${ZEPHYR_FAKES}/ZephyrClockFake.c
            ${ZEPHYR_FAKES}/ZephyrHostnameFake.c
            ${ZEPHYR_FAKES}/ZephyrKernelFake.c
            ${ZEPHYR_FAKES}/ZephyrMutexFake.c
            ${ZEPHYR_FAKES}/ZephyrNetIfFake.c
            ${ZEPHYR_FAKES}/ZephyrSocketFake.c
            ${CMAKE_SOURCE_DIR}/Tests/Support/SyslogFieldParser.cpp
        LIBRARIES
            ConfigLockFake
            ErrorHandlerFake
    )
    target_compile_definitions(SolidSyslogZephyrLoggerTlsOnlyTest PRIVATE
        CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT=0
        CONFIG_SOLIDSYSLOG_LOGGER_TLS=1
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PORT=6515
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_TRUST_TAG=41
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_CLIENT_TAG=\(-1\)
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_TAG_COUNT=1
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PEER_NAME=""
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PEER_NAME_CHECK=1
        CONFIG_SOLIDSYSLOG_LOGGER_INIT_PRIORITY=90
        CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT=2
        CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME=""
        CONFIG_SOLIDSYSLOG_LOGGER_BUFFER_MESSAGES=3
        CONFIG_SOLIDSYSLOG_LOGGER_DISCARD_POLICY=1
    )
    # The same, in a build that opts out of the peer name check.
    zephyr_add_test(SolidSyslogZephyrLoggerTlsUncheckedTest
        SOURCES
            SolidSyslogZephyrLoggerTlsUncheckedTest.cpp
            ZephyrLoggerApplicationFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLogger.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStructuredData_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorHandler_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerCapture_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreReadiness_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTls.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTcp_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerScratch_Stack.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerChannel_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStore_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerThread_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounter.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounterStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrClock.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHostname.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerOrigin_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTimeQuality_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerUdp_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutex.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutexStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolver.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolverStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrStream.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrStreamStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSysUpTime.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrTlsPeerInspection_None.c
            ${ZEPHYR_FAKES}/ZephyrAtomicFake.c
            ${ZEPHYR_FAKES}/ZephyrClockFake.c
            ${ZEPHYR_FAKES}/ZephyrHostnameFake.c
            ${ZEPHYR_FAKES}/ZephyrKernelFake.c
            ${ZEPHYR_FAKES}/ZephyrMutexFake.c
            ${ZEPHYR_FAKES}/ZephyrNetIfFake.c
            ${ZEPHYR_FAKES}/ZephyrSocketFake.c
            ${CMAKE_SOURCE_DIR}/Tests/Support/SyslogFieldParser.cpp
        LIBRARIES
            ConfigLockFake
            ErrorHandlerFake
    )
    target_compile_definitions(SolidSyslogZephyrLoggerTlsUncheckedTest PRIVATE
        CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT=0
        CONFIG_SOLIDSYSLOG_LOGGER_TLS=1
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PORT=6515
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_TRUST_TAG=41
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_CLIENT_TAG=\(-1\)
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_TAG_COUNT=1
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PEER_NAME=""
        CONFIG_SOLIDSYSLOG_LOGGER_TLS_PEER_NAME_CHECK=0
        CONFIG_SOLIDSYSLOG_LOGGER_INIT_PRIORITY=90
        CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT=2
        CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME=""
        CONFIG_SOLIDSYSLOG_LOGGER_BUFFER_MESSAGES=3
        CONFIG_SOLIDSYSLOG_LOGGER_DISCARD_POLICY=1
    )
    # The same logger with a store directly on the flash partition the
    # devicetree chooses: UDP alone, and nothing optional.
    zephyr_add_test(SolidSyslogZephyrLoggerFlashStoreTest
        SOURCES
            SolidSyslogZephyrLoggerFlashStoreTest.cpp
            ZephyrLoggerApplicationFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLogger.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStructuredData_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorHandler_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerCapture_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreReadiness_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerUdp.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerScratch_Stack.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerChannel_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStore.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreDevice_Flash.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStorePolicy_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerThread_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerOrigin_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTcp_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTls_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTimeQuality_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounter.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounterStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrClock.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagram.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagramStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHostname.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutex.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutexStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlash.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashReadback_Assumed.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashReadback_Reported.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolver.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolverStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSysUpTime.c
            ${ZEPHYR_FAKES}/ZephyrAtomicFake.c
            ${ZEPHYR_FAKES}/ZephyrClockFake.c
            ${ZEPHYR_FAKES}/ZephyrFlashFake.c
            ${ZEPHYR_FAKES}/ZephyrHostnameFake.c
            ${ZEPHYR_FAKES}/ZephyrKernelFake.c
            ${ZEPHYR_FAKES}/ZephyrMutexFake.c
            ${ZEPHYR_FAKES}/ZephyrNetIfFake.c
            ${ZEPHYR_FAKES}/ZephyrSocketFake.c
        LIBRARIES
            ConfigLockFake
            ErrorHandlerFake
    )
    target_compile_definitions(SolidSyslogZephyrLoggerFlashStoreTest PRIVATE
        CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT=0
        SOLIDSYSLOG_ZEPHYR_FLASH_REPORTS_READBACK=1
        CONFIG_SOLIDSYSLOG_LOGGER_UDP=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_FLASH=1
        # The one partition the flash fake holds.
        ZEPHYR_FAKES_PARTITION_ID_OF_solidsyslog_store_partition=3
        CONFIG_SOLIDSYSLOG_LOGGER_INIT_PRIORITY=90
        CONFIG_SOLIDSYSLOG_LOGGER_UDP_PORT=6514
        CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT=0
        CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME=""
        CONFIG_SOLIDSYSLOG_LOGGER_BUFFER_MESSAGES=3
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_MAX_BLOCKS=3
        # Newest, which a store given no policy does not apply.
        CONFIG_SOLIDSYSLOG_LOGGER_DISCARD_POLICY=1
    )

    # The flash store again, sealed with AES-256-GCM, which asks the
    # application whether the store is ready.
    zephyr_add_test(SolidSyslogZephyrLoggerSealedFlashStoreTest
        SOURCES
            SolidSyslogZephyrLoggerSealedFlashStoreTest.cpp
            ZephyrLoggerApplicationFake.c
            ZephyrLoggerApplicationStoreFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLogger.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStructuredData_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorHandler_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerCapture_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreReadiness_Asked.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerUdp.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerScratch_Stack.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerChannel_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStore.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreDevice_Flash.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStorePolicy_AesGcm.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAesGcmPolicy.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAesGcmPolicyStatic.c
            ${ZEPHYR_FAKES}/ZephyrPsaFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerThread_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerOrigin_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTcp_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTls_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTimeQuality_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounter.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounterStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrClock.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagram.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagramStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHostname.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutex.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutexStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlash.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashReadback_Assumed.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashReadback_Reported.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolver.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolverStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSysUpTime.c
            ${ZEPHYR_FAKES}/ZephyrAtomicFake.c
            ${ZEPHYR_FAKES}/ZephyrClockFake.c
            ${ZEPHYR_FAKES}/ZephyrFlashFake.c
            ${ZEPHYR_FAKES}/ZephyrHostnameFake.c
            ${ZEPHYR_FAKES}/ZephyrKernelFake.c
            ${ZEPHYR_FAKES}/ZephyrMutexFake.c
            ${ZEPHYR_FAKES}/ZephyrNetIfFake.c
            ${ZEPHYR_FAKES}/ZephyrSocketFake.c
        LIBRARIES
            ConfigLockFake
            ErrorHandlerFake
    )
    target_compile_definitions(SolidSyslogZephyrLoggerSealedFlashStoreTest PRIVATE
        CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT=0
        SOLIDSYSLOG_ZEPHYR_FLASH_REPORTS_READBACK=1
        CONFIG_SOLIDSYSLOG_LOGGER_UDP=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_FLASH=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_POLICY_AES_GCM=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_KEY_ID=0x30000002
        # The one partition the flash fake holds.
        ZEPHYR_FAKES_PARTITION_ID_OF_solidsyslog_store_partition=3
        CONFIG_SOLIDSYSLOG_LOGGER_INIT_PRIORITY=90
        CONFIG_SOLIDSYSLOG_LOGGER_UDP_PORT=6514
        CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT=0
        CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME=""
        CONFIG_SOLIDSYSLOG_LOGGER_BUFFER_MESSAGES=3
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_MAX_BLOCKS=3
        # Newest, which a store given no policy does not apply.
        CONFIG_SOLIDSYSLOG_LOGGER_DISCARD_POLICY=1
        CONFIG_SOLIDSYSLOG_LOGGER_ASKS_STORE_READY=1
    )

    # The same logger with a store in files sealed with HMAC-SHA-256, which
    # asks the application whether the store is ready: UDP alone, and the
    # service thread.
    zephyr_add_test(SolidSyslogZephyrLoggerFileStoreTest
        SOURCES
            SolidSyslogZephyrLoggerFileStoreTest.cpp
            ZephyrLoggerApplicationFake.c
            ZephyrLoggerApplicationStoreFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLogger.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStructuredData_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorHandler_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerCapture_Always.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreReadiness_Asked.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerUdp.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerScratch_Stack.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerChannel_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStore.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStoreDevice_Files.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerStorePolicy_HmacSha256.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHmacSha256Policy.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHmacSha256PolicyStatic.c
            ${ZEPHYR_FAKES}/ZephyrPsaFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerThread.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBuffer.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBufferErrorsName.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSignalBufferStatic.c
            ${ZEPHYR_FAKES}/ZephyrSemFake.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerOrigin_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTcp_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTls_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrLoggerTimeQuality_None.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounter.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounterStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrClock.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagram.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagramStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrFsFile.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrFsFileStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrHostname.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutex.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrMutexStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolver.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolverStatic.c
            ${ZEPHYR_SOURCE}/SolidSyslogZephyrSysUpTime.c
            ${ZEPHYR_FAKES}/ZephyrAtomicFake.c
            ${ZEPHYR_FAKES}/ZephyrClockFake.c
            ${ZEPHYR_FAKES}/ZephyrFsFake.c
            ${ZEPHYR_FAKES}/ZephyrHostnameFake.c
            ${ZEPHYR_FAKES}/ZephyrKernelFake.c
            ${ZEPHYR_FAKES}/ZephyrMutexFake.c
            ${ZEPHYR_FAKES}/ZephyrNetIfFake.c
            ${ZEPHYR_FAKES}/ZephyrSocketFake.c
        LIBRARIES
            ConfigLockFake
            ErrorHandlerFake
    )
    target_compile_definitions(SolidSyslogZephyrLoggerFileStoreTest PRIVATE
        CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT=0
        CONFIG_SOLIDSYSLOG_LOGGER_UDP=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_FILES=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_POLICY_HMAC_SHA256=1
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_KEY_ID=0x30000001
        CONFIG_SOLIDSYSLOG_LOGGER_THREAD=1
        CONFIG_SOLIDSYSLOG_LOGGER_THREAD_STACK_SIZE=2048
        CONFIG_SOLIDSYSLOG_LOGGER_THREAD_PRIORITY=7
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_PATH_PREFIX="/lfs/syslog"
        CONFIG_SOLIDSYSLOG_LOGGER_INIT_PRIORITY=90
        CONFIG_SOLIDSYSLOG_LOGGER_UDP_PORT=6514
        CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TRANSPORT=0
        CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME=""
        CONFIG_SOLIDSYSLOG_LOGGER_BUFFER_MESSAGES=3
        CONFIG_SOLIDSYSLOG_LOGGER_STORE_MAX_BLOCKS=3
        # Newest, which a store given no policy does not apply.
        CONFIG_SOLIDSYSLOG_LOGGER_DISCARD_POLICY=1
        CONFIG_SOLIDSYSLOG_LOGGER_ASKS_STORE_READY=1
    )
endif()

# Both modes of the one class: the system call as a direct call, and as a trap
# into its verification function, which only a build with user mode compiles.
zephyr_add_test(SolidSyslogZephyrChannelTest
    SOURCES
        SolidSyslogZephyrChannelTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrChannel.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrChannelStatic.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrChannelUserMode.c
        ${ZEPHYR_FAKES}/ZephyrUserModeFake.c
        ${CMAKE_SOURCE_DIR}/Tests/SenderFake.c
        ${CMAKE_SOURCE_DIR}/Tests/Support/SyslogFieldParser.cpp
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
    INCLUDES
        ${CMAKE_SOURCE_DIR}/Tests
)
target_compile_definitions(SolidSyslogZephyrChannelTest PRIVATE CONFIG_USERSPACE=1)

# The counter's own tests beside the shared AtomicCounter contract suite.
zephyr_add_test(SolidSyslogZephyrAtomicCounterTest
    SOURCES
        ${CMAKE_SOURCE_DIR}/Tests/SolidSyslogAtomicCounterContractTest.cpp
        SolidSyslogZephyrAtomicCounterTest.cpp
        SolidSyslogZephyrAtomicCounterPoolTest.cpp
        SolidSyslogZephyrAtomicCounterTestHelper.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounter.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAtomicCounterStatic.c
        ${ZEPHYR_FAKES}/ZephyrAtomicFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
    INCLUDES
        ${CMAKE_SOURCE_DIR}/Tests
)

zephyr_add_test(SolidSyslogZephyrAddressTest
    SOURCES
        SolidSyslogZephyrAddressTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

zephyr_add_test(SolidSyslogZephyrResolverTest
    SOURCES
        SolidSyslogZephyrResolverTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolver.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrResolverStatic.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
        ${ZEPHYR_FAKES}/ZephyrNetIfFake.c
        ${ZEPHYR_FAKES}/ZephyrSocketFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

zephyr_add_test(SolidSyslogZephyrDatagramTest
    SOURCES
        SolidSyslogZephyrDatagramTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagram.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrDatagramStatic.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
        ${ZEPHYR_FAKES}/ZephyrSocketFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

zephyr_add_test(SolidSyslogZephyrStreamTest
    SOURCES
        SolidSyslogZephyrStreamTest.cpp
        SolidSyslogZephyrStreamTlsTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrStream.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrStreamPinned.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrStreamStatic.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddress.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAddressStatic.c
        ${ZEPHYR_FAKES}/ZephyrSocketFake.c
        ${ZEPHYR_FAKES}/ZephyrTlsPeerInspectionFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

zephyr_add_test(SolidSyslogZephyrFsFileTest
    SOURCES
        SolidSyslogZephyrFsFileTest.cpp
        SolidSyslogZephyrFsFilePoolTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrFsFile.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrFsFileStatic.c
        ${ZEPHYR_FAKES}/ZephyrFsFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

zephyr_add_test(SolidSyslogZephyrNorFlashTest
    SOURCES
        SolidSyslogZephyrNorFlashTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlash.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashErrorsName.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashReadback_Assumed.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashReadback_Reported.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashStatic.c
        ${ZEPHYR_FAKES}/ZephyrFlashFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)
target_compile_definitions(SolidSyslogZephyrNorFlashTest PRIVATE
    SOLIDSYSLOG_ZEPHYR_FLASH_REPORTS_READBACK=1
)

zephyr_add_test(SolidSyslogZephyrNorFlashReadbackAssumedTest
    SOURCES
        SolidSyslogZephyrNorFlashReadbackAssumedTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlash.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashErrorsName.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashReadback_Assumed.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashReadback_Reported.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrNorFlashStatic.c
        ${ZEPHYR_FAKES}/ZephyrFlashFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

zephyr_add_test(SolidSyslogZephyrHmacSha256PolicyTest
    SOURCES
        SolidSyslogZephyrHmacSha256PolicyTest.cpp
        SolidSyslogZephyrHmacSha256PolicyPoolTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrHmacSha256Policy.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrHmacSha256PolicyStatic.c
        ${ZEPHYR_FAKES}/ZephyrPsaFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

zephyr_add_test(SolidSyslogZephyrAesGcmPolicyTest
    SOURCES
        SolidSyslogZephyrAesGcmPolicyTest.cpp
        SolidSyslogZephyrAesGcmPolicyPoolTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAesGcmPolicy.c
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrAesGcmPolicyStatic.c
        ${ZEPHYR_FAKES}/ZephyrPsaFake.c
    LIBRARIES
        ConfigLockFake
        ErrorHandlerFake
)

# The two bodies a build chooses between for why Zephyr refused a peer.
zephyr_add_test(SolidSyslogZephyrTlsPeerInspectionNoneTest
    SOURCES
        SolidSyslogZephyrTlsPeerInspectionNoneTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrTlsPeerInspection_None.c
        ${ZEPHYR_FAKES}/ZephyrSocketFake.c
)

zephyr_add_test(SolidSyslogZephyrTlsPeerInspectionCallbackTest
    SOURCES
        SolidSyslogZephyrTlsPeerInspectionCallbackTest.cpp
        ${ZEPHYR_SOURCE}/SolidSyslogZephyrTlsPeerInspection_Callback.c
        ${ZEPHYR_FAKES}/ZephyrPsaFake.c
        ${ZEPHYR_FAKES}/ZephyrSocketFake.c
        ${ZEPHYR_FAKES}/ZephyrTlsCredentialsFake.c
)
target_compile_definitions(SolidSyslogZephyrTlsPeerInspectionCallbackTest PRIVATE
    CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION=1
)
