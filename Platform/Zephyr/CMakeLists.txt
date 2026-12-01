# Zephyr adapter pack. An INTERFACE library rather than a precompiled one:
# Zephyr's headers come from the consumer's Zephyr workspace, configured by the
# consumer's Kconfig, so these sources compile in the CONSUMER's build.
#
# A Zephyr application does not come through this file. It names the repository
# as a Zephyr module, and zephyr/CMakeLists.txt builds the classes its Kconfig
# selects from the same source list. This file serves the root build: the unit
# tests, which need no Zephyr tree because Tests/Support/ZephyrFakes supplies
# the headers, and the generated manifest.

include(${CMAKE_CURRENT_SOURCE_DIR}/Source/Sources.cmake)

add_library(SolidSyslogZephyr INTERFACE)

foreach(zephyr_class IN LISTS SOLIDSYSLOG_ZEPHYR_CLASSES)
    foreach(zephyr_source IN LISTS SOLIDSYSLOG_ZEPHYR_${zephyr_class}_SOURCES)
        target_sources(SolidSyslogZephyr INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/Source/${zephyr_source})
    endforeach()
endforeach()

target_include_directories(SolidSyslogZephyr INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/Interface
    ${CMAKE_CURRENT_SOURCE_DIR}/Source
    ${SolidSyslog_SOURCE_DIR}/Core/Source             # SolidSyslogPoolAllocator.h
)

target_link_libraries(SolidSyslogZephyr INTERFACE SolidSyslogTunables)

add_library(SolidSyslog::Zephyr ALIAS SolidSyslogZephyr)

solidsyslog_install_public_headers()
