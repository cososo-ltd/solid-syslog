# Tests/Lwip — host-side unit tests for the lwIP Raw API adapters under
# Platform/LwipRaw/Source/. Each test executable recompiles the adapter
# source under test against the LwipFakes config + the real lwIP headers
# from $LWIP_PATH/src/include.
#
# Why a separate executable per platform (vs. bundling into the main
# Tests/SolidSyslogTests):
#  - lwIP's opt.h has hundreds of #ifdef configurations; including it in
#    the mega-test executable trips cppcheck's `toomanyconfigs` limit.
#  - Cleaner cppcheck story: production .c files still get cppchecked
#    (default C_CPPCHECK property inherited), only the .cpp test files
#    skip cppcheck via CXX_CPPCHECK="". David's non-negotiable: platform
#    production code must be checked.
#  - Scales linearly: the next OS (Zephyr, VxWorks) gets its own Tests/X/
#    mirroring this layout.
#
# Gated by LWIP_PATH at the top-level (this CMakeLists is only entered
# when the env var is set).

set(LWIP_TEST_INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Interface
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source
    ${CMAKE_SOURCE_DIR}/Core/Interface
    ${CMAKE_SOURCE_DIR}/Core/Source
    ${CMAKE_SOURCE_DIR}/Tests/Support
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Interface
    ${SOLIDSYSLOG_LWIP_PATH}/src/include
)

# lwIP host-side fakes — recompiled into each test exe that needs them, mirroring
# the FreeRtosFakes pattern (sources live under Tests/Support/LwipFakes/Source/,
# pulled inline rather than wrapped as a static lib).
set(LWIP_FAKE_SOURCES
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipFakeMarshalGuard.cpp
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipPbufFake.c
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipTcpFake.c
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipUdpFake.c
)

# lwIP upstream parser. Wrapped as a STATIC library with cppcheck disabled
# so the `toomanyconfigs` warning from opt.h's #ifdef forest doesn't fail
# our build. We don't audit upstream lwIP code — that is lwIP's concern.
# Our own Platform/LwipRaw/Source/ files in the test executables below
# remain cppchecked because their target's default C_CPPCHECK is honoured.
add_library(LwipUpstreamParser STATIC
    ${SOLIDSYSLOG_LWIP_PATH}/src/core/ipv4/ip4_addr.c
    ${SOLIDSYSLOG_LWIP_PATH}/src/core/ipv6/ip6_addr.c
    ${SOLIDSYSLOG_LWIP_PATH}/src/core/ip.c
    ${SOLIDSYSLOG_LWIP_PATH}/src/core/def.c
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipParserStubs.c
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipNetifFake.c
)
target_include_directories(LwipUpstreamParser PRIVATE ${LWIP_TEST_INCLUDE_DIRS})
# Upstream lwIP is not held to this tree's warning set, and ip6_addr.c does not
# pass -Wconversion; the relaxation is per file so our own LwipParserStubs.c,
# which satisfies the input paths the parsers reference without calling, keeps
# the full set.
set_source_files_properties(${SOLIDSYSLOG_LWIP_PATH}/src/core/ipv6/ip6_addr.c
    PROPERTIES COMPILE_OPTIONS -w)
set_target_properties(LwipUpstreamParser PROPERTIES
    C_CPPCHECK ""
)

# ---- SolidSyslogLwipRawAddressTest ----

add_executable(SolidSyslogLwipRawAddressTest
    SolidSyslogLwipRawAddressTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipFakeMarshalGuard.cpp
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddress.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddressStatic.c
)

target_link_libraries(SolidSyslogLwipRawAddressTest PRIVATE
    ${PROJECT_NAME}
    ConfigLockFake
    ErrorHandlerFake
    LwipUpstreamParser
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogLwipRawAddressTest PRIVATE ${LWIP_TEST_INCLUDE_DIRS})

# Disable cppcheck on the C++ test sources only — they pull in lwIP's
# opt.h with too many #ifdef paths for cppcheck. The production .c files
# above still get cppchecked via the default C_CPPCHECK inherited from
# CMAKE_C_CPPCHECK (set in the top-level CMakeLists when ENABLE_CPPCHECK).
set_target_properties(SolidSyslogLwipRawAddressTest PROPERTIES
    CXX_CPPCHECK ""
)

solidsyslog_add_test(SolidSyslogLwipRawAddressTest)

# ---- SolidSyslogLwipRawResolverTest ----

add_executable(SolidSyslogLwipRawResolverTest
    SolidSyslogLwipRawResolverTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipFakeMarshalGuard.cpp
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddress.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddressStatic.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawMarshal.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawResolver.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawResolverStatic.c
)

target_link_libraries(SolidSyslogLwipRawResolverTest PRIVATE
    ${PROJECT_NAME}
    ConfigLockFake
    ErrorHandlerFake
    LwipUpstreamParser
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogLwipRawResolverTest PRIVATE ${LWIP_TEST_INCLUDE_DIRS})

set_target_properties(SolidSyslogLwipRawResolverTest PROPERTIES
    CXX_CPPCHECK ""
)

solidsyslog_add_test(SolidSyslogLwipRawResolverTest)

# ---- SolidSyslogLwipRawDnsResolverTest ----

add_executable(SolidSyslogLwipRawDnsResolverTest
    SolidSyslogLwipRawDnsResolverTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipFakeMarshalGuard.cpp
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipDnsFake.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddress.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddressStatic.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawMarshal.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawDnsResolver.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawDnsResolverStatic.c
)
# NB LwipDnsFake.c + the marshal are listed now (not slice-1 strict-minimal) so
# the executable's source set is stable across the async-bridge slices that
# follow; the slice-1 Resolve stub simply touches neither yet.

target_link_libraries(SolidSyslogLwipRawDnsResolverTest PRIVATE
    ${PROJECT_NAME}
    ConfigLockFake
    ErrorHandlerFake
    LwipUpstreamParser
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogLwipRawDnsResolverTest PRIVATE ${LWIP_TEST_INCLUDE_DIRS})

set_target_properties(SolidSyslogLwipRawDnsResolverTest PROPERTIES
    CXX_CPPCHECK ""
)

solidsyslog_add_test(SolidSyslogLwipRawDnsResolverTest)

# ---- SolidSyslogLwipRawDatagramTest ----

add_executable(SolidSyslogLwipRawDatagramTest
    SolidSyslogLwipRawDatagramTest.cpp
    main.cpp
    ${LWIP_FAKE_SOURCES}
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddress.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddressStatic.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawDatagram.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawDatagramStatic.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawMarshal.c
)

target_link_libraries(SolidSyslogLwipRawDatagramTest PRIVATE
    ${PROJECT_NAME}
    ConfigLockFake
    ErrorHandlerFake
    LwipUpstreamParser
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogLwipRawDatagramTest PRIVATE ${LWIP_TEST_INCLUDE_DIRS})

set_target_properties(SolidSyslogLwipRawDatagramTest PROPERTIES
    CXX_CPPCHECK ""
)

solidsyslog_add_test(SolidSyslogLwipRawDatagramTest)

# ---- SolidSyslogLwipRawTcpStreamTest ----

add_executable(SolidSyslogLwipRawTcpStreamTest
    SolidSyslogLwipRawTcpStreamTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipFakeMarshalGuard.cpp
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipPbufFake.c
    ${CMAKE_SOURCE_DIR}/Tests/Support/LwipFakes/Source/LwipTcpFake.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddress.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawAddressStatic.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawMarshal.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawTcpKeepaliveIdleOnly.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawTcpStream.c
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawTcpStreamStatic.c
)

target_link_libraries(SolidSyslogLwipRawTcpStreamTest PRIVATE
    ${PROJECT_NAME}
    ConfigLockFake
    ErrorHandlerFake
    LwipUpstreamParser
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogLwipRawTcpStreamTest PRIVATE ${LWIP_TEST_INCLUDE_DIRS})

set_target_properties(SolidSyslogLwipRawTcpStreamTest PROPERTIES
    CXX_CPPCHECK ""
)

solidsyslog_add_test(SolidSyslogLwipRawTcpStreamTest)

# ---- SolidSyslogLwipRawTcpKeepaliveTest ----
#
# The LWIP_TCP_KEEPALIVE=1 half of the pair. The whole-file gate means only one
# of the two keepalive translation units compiles per build, so each gets its
# own executable rather than a conditional inside a shared one.

add_executable(SolidSyslogLwipRawTcpKeepaliveTest
    SolidSyslogLwipRawTcpKeepaliveTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawTcpKeepaliveAll.c
)

target_compile_definitions(SolidSyslogLwipRawTcpKeepaliveTest PRIVATE LWIP_TCP_KEEPALIVE=1)

target_link_libraries(SolidSyslogLwipRawTcpKeepaliveTest PRIVATE
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogLwipRawTcpKeepaliveTest PRIVATE ${LWIP_TEST_INCLUDE_DIRS})

set_target_properties(SolidSyslogLwipRawTcpKeepaliveTest PROPERTIES
    CXX_CPPCHECK ""
)

solidsyslog_add_test(SolidSyslogLwipRawTcpKeepaliveTest)

# ---- SolidSyslogLwipRawTcpKeepaliveIdleOnlyTest ----
#
# The other half: a stack built without LWIP_TCP_KEEPALIVE. No compile
# definition, because lwIP's opt.h defaults the option off.

add_executable(SolidSyslogLwipRawTcpKeepaliveIdleOnlyTest
    SolidSyslogLwipRawTcpKeepaliveIdleOnlyTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawTcpKeepaliveIdleOnly.c
)

target_link_libraries(SolidSyslogLwipRawTcpKeepaliveIdleOnlyTest PRIVATE
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogLwipRawTcpKeepaliveIdleOnlyTest PRIVATE ${LWIP_TEST_INCLUDE_DIRS})

set_target_properties(SolidSyslogLwipRawTcpKeepaliveIdleOnlyTest PROPERTIES
    CXX_CPPCHECK ""
)

solidsyslog_add_test(SolidSyslogLwipRawTcpKeepaliveIdleOnlyTest)

# ---- SolidSyslogLwipRawMarshalTest ----

add_executable(SolidSyslogLwipRawMarshalTest
    SolidSyslogLwipRawMarshalTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Platform/LwipRaw/Source/SolidSyslogLwipRawMarshal.c
)

target_link_libraries(SolidSyslogLwipRawMarshalTest PRIVATE
    ${PROJECT_NAME}
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogLwipRawMarshalTest PRIVATE ${LWIP_TEST_INCLUDE_DIRS})

set_target_properties(SolidSyslogLwipRawMarshalTest PROPERTIES
    CXX_CPPCHECK ""
)

solidsyslog_add_test(SolidSyslogLwipRawMarshalTest)
