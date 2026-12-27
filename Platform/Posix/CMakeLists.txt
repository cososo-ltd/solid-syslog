target_sources(${PROJECT_NAME} PRIVATE
    Source/SolidSyslogPosixChannel.c
    Source/SolidSyslogPosixChannelReceiver.c
    Source/SolidSyslogPosixChannelReceiverStatic.c
    Source/SolidSyslogPosixChannelStatic.c
    Source/SolidSyslogPosixChannelWire.c
    Source/SolidSyslogPosixClock.c
    Source/SolidSyslogPosixHostname.c
    Source/SolidSyslogPosixMutex.c
    Source/SolidSyslogPosixMutexStatic.c
    Source/SolidSyslogPosixProcessId.c
    Source/SolidSyslogPosixSysUpTime.c
    Source/SolidSyslogPosixSleep.c
    Source/SolidSyslogPosixAddress.c
    Source/SolidSyslogPosixAddressStatic.c
    Source/SolidSyslogPosixResolver.c
    Source/SolidSyslogPosixResolverStatic.c
    Source/SolidSyslogPosixDualStackResolver.c
    Source/SolidSyslogPosixDualStackResolverStatic.c
    Source/SolidSyslogPosixDatagram.c
    Source/SolidSyslogPosixDatagramStatic.c
    Source/SolidSyslogPosixDualStackDatagram.c
    Source/SolidSyslogPosixDualStackDatagramStatic.c
    Source/SolidSyslogPosixTcpStream.c
    Source/SolidSyslogPosixTcpStreamStatic.c
    Source/SolidSyslogPosixFile.c
    Source/SolidSyslogPosixFileStatic.c
)

target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Interface)

solidsyslog_install_public_headers()
