# Gives a test executable its ctest entry and enrols it for the `junit` target in
# one call, so neither can be added without the other. `junit` can only take a
# POST_BUILD command from this directory, which defines it, so the target is
# recorded here and registered beside `junit` below. Call it from the file that
# defines the executable, after add_executable.
function(solidsyslog_add_test test_target)
    add_test(NAME ${test_target} COMMAND ${test_target})
    set_property(GLOBAL APPEND PROPERTY SOLIDSYSLOG_JUNIT_TEST_TARGETS ${test_target})
endfunction()

if(SOLIDSYSLOG_POSIX OR SOLIDSYSLOG_WINSOCK)
    add_subdirectory(Support)
endif()

if(SOLIDSYSLOG_POSIX OR (SOLIDSYSLOG_WINSOCK AND HAVE_WINDOWS_PLATFORM))
    add_subdirectory(Bdd/Targets)
endif()

# Each platform's unit tests follow that platform's own switch, so a lane which
# turns one off stops building its tests too. Unlike the platforms themselves,
# these DO need the upstream tree — they compile against the real lwip/*.h,
# FreeRTOS.h and ff.h — which is why the top-level CMakeLists demands a path for
# every selected platform when SOLIDSYSLOG_BUILD_TESTING is on.
#
# A devcontainer build sets no platform list, so both FreeRTOS networking stacks
# are selected from the environment and both stacks' tests build together — you
# can work on lwIP and Plus-TCP in one tree without reconfiguring. That has
# always been true by accident of the gating; say it out loud so a future change
# to platform selection cannot quietly halve the suite.
if(SOLIDSYSLOG_LWIPRAW AND SOLIDSYSLOG_PLUSTCP)
    message(STATUS "SolidSyslog tests: both FreeRTOS networking stacks selected — lwIP and Plus-TCP suites build together.")
endif()
if(SOLIDSYSLOG_FREERTOS)
    add_subdirectory(Support/FreeRtosFakes)
    add_subdirectory(FreeRtos)
endif()

# CmsisRtos is the one pack whose tests need no upstream tree — the fakes supply
# cmsis_os2.h outright — so its switch is on by default and these build wherever
# the rest of the suite does.
if(SOLIDSYSLOG_CMSISRTOS)
    add_subdirectory(Support/CmsisRtosFakes)
    add_subdirectory(CmsisRtos)
endif()

# VxWorks64 is fake-backed the same way: the fakes supply the VxWorks headers
# outright, so these build wherever the rest of the suite does.
if(SOLIDSYSLOG_VXWORKS64)
    add_subdirectory(Support/VxWorks64Fakes)
    add_subdirectory(VxWorks64)
endif()

# Zephyr is fake-backed as well: the fakes supply Zephyr's headers, so these
# build wherever the rest of the suite does.
if(SOLIDSYSLOG_ZEPHYR)
    add_subdirectory(Support/ZephyrFakes)
    add_subdirectory(Zephyr)
endif()

if(SOLIDSYSLOG_FATFS)
    add_subdirectory(Support/FatFsFakes)
    add_subdirectory(FatFs)
endif()

if(SOLIDSYSLOG_PLUSFAT)
    add_subdirectory(Support/PlusFatFakes)
    add_subdirectory(PlusFat)
endif()

if(SOLIDSYSLOG_LITTLEFS)
    add_subdirectory(Support/LittleFsFakes)
    add_subdirectory(LittleFs)
    add_subdirectory(LittleFsIntegration)
endif()

if(SOLIDSYSLOG_LWIPRAW)
    add_subdirectory(Lwip)
endif()

if(SOLIDSYSLOG_LWIPSOCKET)
    add_subdirectory(LwipSocket)
endif()

if(SOLIDSYSLOG_MBEDTLS)
    add_subdirectory(MbedTls)
    add_subdirectory(MbedTlsIntegration)
endif()

if(SOLIDSYSLOG_WOLFSSL)
    # The wolfSSL suites run every anchored-pin body against this install: the
    # stream suites take the in-callback body from its flags, and the
    # after-handshake executables preset theirs. The pack is content with
    # either flag; the suites need both. Each result is checked afresh, so a
    # corrected path is seen on the next configure.
    set(CMAKE_REQUIRED_INCLUDES "${SOLIDSYSLOG_WOLFSSL_DIR}/include")
    foreach(flag WOLFSSL_ALWAYS_VERIFY_CB KEEP_PEER_CERT)
        unset(SOLIDSYSLOG_WOLFSSL_DEFINES_${flag} CACHE)
        check_symbol_exists(${flag} "wolfssl/options.h;wolfssl/wolfcrypt/settings.h"
            SOLIDSYSLOG_WOLFSSL_DEFINES_${flag})
        if(NOT SOLIDSYSLOG_WOLFSSL_DEFINES_${flag})
            message(FATAL_ERROR
                "Tests: the wolfSSL suites need the install at SOLIDSYSLOG_WOLFSSL_DIR "
                "('${SOLIDSYSLOG_WOLFSSL_DIR}') built with ${flag}, because they run every "
                "anchored-pin body against it.")
        endif()
    endforeach()
    unset(CMAKE_REQUIRED_INCLUDES)
    add_subdirectory(WolfSsl)
    add_subdirectory(WolfSslIntegration)
endif()

set(TEST_SOURCES
    SolidSyslogTest.cpp
    BlockDeviceFakeTest.cpp
    StoreBenchTest.cpp
    ScenarioBenchTest.cpp
    SolidSyslogServiceHeldRecordTest.cpp
    SolidSyslogServiceDestinationKnownTest.cpp
    SolidSyslogServiceStoreReadyTest.cpp
    SolidSyslogCaptureStateTest.cpp
    SolidSyslogPoolTest.cpp
    SolidSyslogTunablesTest.cpp
    SolidSyslogSwitchingSenderTest.cpp
    SolidSyslogMetaSdTest.cpp
    SolidSyslogTimeQualitySdTest.cpp
    SolidSyslogOriginSdTest.cpp
    SolidSyslogPassthroughBufferTest.cpp
    SolidSyslogCircularBufferTest.cpp
    SolidSyslogPoolAllocatorTest.cpp
    SolidSyslogStreamOpenHealthTest.cpp
    SolidSyslogNullBlockDeviceTest.cpp
    SolidSyslogNullBufferTest.cpp
    SolidSyslogNullDatagramTest.cpp
    SolidSyslogNullFileTest.cpp
    SolidSyslogNullResolverTest.cpp
    SolidSyslogNullStreamTest.cpp
    SolidSyslogNullMutexTest.cpp
    SolidSyslogStackScratchTest.cpp
    SolidSyslogLogScratchTest.cpp
    SolidSyslogSharedScratchTest.cpp
    SolidSyslogNullSdTest.cpp
    SolidSyslogSdValueTest.cpp
    SolidSyslogSdElementTest.cpp
    SolidSyslogHeaderFieldTest.cpp
    SolidSyslogEndpointHostTest.cpp
    SolidSyslogNullSenderTest.cpp
    SolidSyslogNullStoreTest.cpp
    SolidSyslogNullSecurityPolicyTest.cpp
    SolidSyslogCrc16Test.cpp
    SolidSyslogTlsFingerprintTest.cpp
    SolidSyslogCrc16PolicyTest.cpp
    SolidSyslogPrivalTest.cpp
    SolidSyslogErrorTest.cpp
    SolidSyslogErrorNamesTest.cpp
    SolidSyslogPendingEventsTest.cpp
    SolidSyslogServiceEventReportTest.cpp
    SolidSyslogPassthroughReportTest.cpp
    SolidSyslogConfigLockTest.cpp
    SolidSyslogFormatterTest.cpp
    SolidSyslogTimestampFormatterTest.cpp
    SolidSyslogMessageFormatterTest.cpp
    InvalidPrival.c
    SolidSyslogMessageFormatterRequestTest.cpp
    SolidSyslogLogRequestTest.cpp
    SolidSyslogChannelTest.cpp
    SolidSyslogNullChannelTest.cpp
    SolidSyslogUdpPayloadTest.cpp
    BufferFakeTest.cpp
    BufferFake.c
    MutexFake.c
    ScratchFake.c
    StoreFakeTest.cpp
    StoreFake.c
    SenderFakeTest.cpp
    SenderFake.c
    DatagramFake.c
    DatagramFakeTest.cpp
    StringFakeTest.cpp
    StringFake.c
    FileFakeTest.cpp
    FileFake.c
    StreamFakeTest.cpp
    ResolverFakeTest.cpp
    CounterFakeTest.cpp
    SecurityPolicyFakeTest.cpp
    RamFileFakeTest.cpp
    TestAssert.cpp
    SolidSyslogBlockStoreTest.cpp
    SolidSyslogBlockStoreDrainOrderingTest.cpp
    SolidSyslogBlockDeviceTest.cpp
    SolidSyslogFileBlockDeviceTest.cpp
    NorFlashFakeTest.cpp
    SpiNorFlashPartFakeTest.cpp
    SolidSyslogNullNorFlashTest.cpp
    SolidSyslogNorFlashBlockDeviceTest.cpp
    SolidSyslogNorFlashStoreTest.cpp
    SolidSyslogBlockSequenceTest.cpp
    SolidSyslogBlockSequencePoolTest.cpp
    SolidSyslogRecordStorePoolTest.cpp
    main.cpp
)

if(MSVC)
    list(APPEND TEST_SOURCES Support/SafeStringWindows.c)
else()
    list(APPEND TEST_SOURCES Support/SafeStringStandard.c)
endif()

if(HAVE_ATOMIC_COUNTER)
    list(APPEND TEST_SOURCES
        SolidSyslogAtomicCounterContractTest.cpp
        SolidSyslogNullAtomicCounterTest.cpp
    )
endif()

# Pick exactly one AtomicCounter platform helper to whitebox-include the
# matching impl's .c. Prefer stdatomic when available; fall back to
# Windows Interlocked. Both flags can be true on MSVC 2022+; the elseif
# ensures only one helper is compiled, so there are no duplicate symbols.
if(SOLIDSYSLOG_STDATOMIC)
    list(APPEND TEST_SOURCES
        SolidSyslogStdAtomicCounterTestHelper.c
        SolidSyslogStdAtomicCounterPoolTest.cpp
    )
elseif(SOLIDSYSLOG_WINDOWS AND HAVE_WINDOWS_INTERLOCKED)
    list(APPEND TEST_SOURCES
        SolidSyslogWindowsAtomicCounterTestHelper.c
        SolidSyslogWindowsAtomicCounterPoolTest.cpp
    )
endif()

if(SOLIDSYSLOG_SPINORFLASH)
    list(APPEND TEST_SOURCES SolidSyslogSpiNorFlashTest.cpp)
endif()

if(SOLIDSYSLOG_POSIX)
    list(APPEND TEST_SOURCES
        SolidSyslogPosixChannelReceiverTest.cpp
        SolidSyslogPosixChannelTest.cpp
        SolidSyslogPosixClockTest.cpp
        SolidSyslogPosixMutexTest.cpp
        SolidSyslogPosixSleepTest.cpp
        SolidSyslogPosixSysUpTimeTest.cpp
        ClockFakeTest.cpp
        SolidSyslogUdpSenderTest.cpp
        SolidSyslogStreamSenderTest.cpp
        SolidSyslogPosixFileTest.cpp
        SolidSyslogBlockStorePosixTest.cpp
        SolidSyslogPosixAddressTest.cpp
        SolidSyslogPosixResolverTest.cpp
        SolidSyslogPosixDualStackResolverTest.cpp
        SolidSyslogPosixDatagramTest.cpp
        SolidSyslogPosixDualStackDatagramTest.cpp
        SolidSyslogPosixTcpStreamTest.cpp
        SocketFakeTest.cpp
    )
    # Measures stack depth on a painted thread stack; ASan relocates stack
    # arrays to its fake stack, so the sanitiser lane cannot see the frame.
    if(NOT SANITIZE)
        list(APPEND TEST_SOURCES SolidSyslogScratchStackUsageTest.cpp)
    endif()
endif()

if(SOLIDSYSLOG_OPENSSL)
    list(APPEND TEST_SOURCES
        SolidSyslogOpenSslStreamTest.cpp
        SolidSyslogOpenSslStreamPoolTest.cpp
        SolidSyslogOpenSslHmacSha256PolicyTest.cpp
        SolidSyslogOpenSslAesGcmPolicyTest.cpp
        OpenSslFakeTest.cpp
        OpenSslCredentialsFake.c
        SolidSyslogOpenSslNullCredentialsTest.cpp
        SolidSyslogOpenSslPemFileCredentialsTest.cpp
    )
endif()

if(HAVE_WINDOWS_PLATFORM)
    list(APPEND TEST_SOURCES
        SolidSyslogWindowsClockTest.cpp
        SolidSyslogWindowsFileTest.cpp
        SolidSyslogWindowsHostnameTest.cpp
        SolidSyslogWindowsMutexTest.cpp
        SolidSyslogWindowsProcessIdTest.cpp
        SolidSyslogWindowsSleepTest.cpp
        SolidSyslogWindowsSysUpTimeTest.cpp
    )
endif()

if(SOLIDSYSLOG_WINSOCK)
    list(APPEND TEST_SOURCES
        WinsockFakeTest.cpp
        SolidSyslogWinsockAddressTest.cpp
        SolidSyslogWinsockResolverTest.cpp
        SolidSyslogWinsockDualStackResolverTest.cpp
        SolidSyslogWinsockDatagramTest.cpp
        SolidSyslogWinsockDualStackDatagramTest.cpp
        SolidSyslogWinsockTcpStreamTest.cpp
    )
endif()

add_executable(${PROJECT_NAME}Tests ${TEST_SOURCES})

target_link_libraries(${PROJECT_NAME}Tests PRIVATE ${PROJECT_NAME} ErrorHandlerFake ConfigLockFake BlockDeviceFake NorFlashFake SpiNorFlashPartFake StoreBench ScenarioBench StreamFake ResolverFake CounterFake SecurityPolicyFake RamFileFake AddressFake CppUTest CppUTestExt Threads::Threads)
target_include_directories(${PROJECT_NAME}Tests PRIVATE ${CMAKE_SOURCE_DIR}/Core/Source ${CMAKE_CURRENT_SOURCE_DIR}/Support)

if(SOLIDSYSLOG_STDATOMIC)
    target_include_directories(${PROJECT_NAME}Tests PRIVATE ${CMAKE_SOURCE_DIR}/Platform/StdAtomic/Source)
elseif(SOLIDSYSLOG_WINDOWS AND HAVE_WINDOWS_INTERLOCKED)
    target_include_directories(${PROJECT_NAME}Tests PRIVATE ${CMAKE_SOURCE_DIR}/Platform/Windows/Source)
endif()

# Drives the static_assert in SolidSyslogTunablesTest.cpp when a tunable-override
# preset is active. Default builds leave it undefined; the assertion compiles out.
if(DEFINED SOLIDSYSLOG_TEST_EXPECTED_MAX_MESSAGE_SIZE)
    target_compile_definitions(${PROJECT_NAME}Tests PRIVATE
        SOLIDSYSLOG_TEST_EXPECTED_MAX_MESSAGE_SIZE=${SOLIDSYSLOG_TEST_EXPECTED_MAX_MESSAGE_SIZE})
endif()

if(SOLIDSYSLOG_POSIX)
    target_link_libraries(${PROJECT_NAME}Tests PRIVATE PosixFakes)
    target_include_directories(${PROJECT_NAME}Tests PRIVATE ${CMAKE_SOURCE_DIR}/Platform/Posix/Source)
endif()

if(SOLIDSYSLOG_OPENSSL)
    target_link_libraries(${PROJECT_NAME}Tests PRIVATE OpenSslFakes)
endif()

if(HAVE_WINDOWS_PLATFORM OR SOLIDSYSLOG_WINSOCK)
    target_include_directories(${PROJECT_NAME}Tests PRIVATE ${CMAKE_SOURCE_DIR}/Platform/Windows/Source)
endif()

if(SOLIDSYSLOG_WINSOCK)
    target_link_libraries(${PROJECT_NAME}Tests PRIVATE WinsockFakes)
endif()


# The store sweep (S25.01): its own executable so the per-commit junit run
# stays fast. See Tests/StoreSweep/CMakeLists.txt for the budget.
add_subdirectory(StoreSweep)

# The scenario suite (S44.01): the real Core over the fakes under scripted
# faults and seeded random walks. See Tests/Scenario/CMakeLists.txt.
add_subdirectory(Scenario)

if(SOLIDSYSLOG_OPENSSL)
    add_subdirectory(OpenSslIntegration)
endif()

# Standard CppUTest console output via ctest -V
add_test(NAME ${PROJECT_NAME}Tests COMMAND ${PROJECT_NAME}Tests)

# A coverage build has every run leave its raw profile here, where the
# `coverage` target below merges them. Empty otherwise, and run_junit.cmake
# then leaves the environment alone.
set(SOLIDSYSLOG_PROFRAW_DIR "")
if(COVERAGE)
    set(SOLIDSYSLOG_PROFRAW_DIR ${CMAKE_BINARY_DIR}/profraw)
endif()

# JUnit XML output for CI and the VS Code test explorer.
# Each run records a failure under junit-failures/ instead of aborting, so every
# executable runs and the XML of all of them is written; the check added after
# the last enrolment below fails the target naming each failed executable.
set(SOLIDSYSLOG_JUNIT_FAILURES_DIR ${CMAKE_BINARY_DIR}/junit-failures)
add_custom_target(junit
    COMMAND ${CMAKE_COMMAND} -E remove_directory ${SOLIDSYSLOG_JUNIT_FAILURES_DIR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SOLIDSYSLOG_JUNIT_FAILURES_DIR}
    COMMAND ${CMAKE_COMMAND}
        -DEXECUTABLE=$<TARGET_FILE:${PROJECT_NAME}Tests>
        -DPACKAGE=${PROJECT_NAME}Tests
        -DDIR=${CMAKE_BINARY_DIR}
        -DPROFRAW_DIR=${SOLIDSYSLOG_PROFRAW_DIR}
        -DFAILURES_DIR=${SOLIDSYSLOG_JUNIT_FAILURES_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/run_junit.cmake
    DEPENDS ${PROJECT_NAME}Tests
    COMMENT "Running tests with JUnit XML output"
)

# Each executable enrolled by solidsyslog_add_test runs through run_junit.cmake
# as a POST_BUILD step on the `junit` custom target, so its
# cpputest_<Executable>_<group>.xml files land in the build dir alongside
# SolidSyslogTests' output, each naming the executable they came from. CI's
# junit-* upload-artifact then picks them all up for the Quality Summary panel
# and the published test report. Only executables a configuration actually
# defines are enrolled, so a job running outside a FreeRTOS-aware container
# just runs SolidSyslogTests as before.
function(register_junit_test test_target)
    set(junit_dir ${CMAKE_BINARY_DIR})
    if(ARGC GREATER 1)
        set(junit_dir ${CMAKE_BINARY_DIR}/${ARGV1})
    endif()
    add_custom_command(TARGET junit POST_BUILD
        COMMAND ${CMAKE_COMMAND}
            -DEXECUTABLE=$<TARGET_FILE:${test_target}>
            -DPACKAGE=${test_target}
            -DDIR=${junit_dir}
            -DPROFRAW_DIR=${SOLIDSYSLOG_PROFRAW_DIR}
            -DFAILURES_DIR=${SOLIDSYSLOG_JUNIT_FAILURES_DIR}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/run_junit.cmake
        COMMENT "Running ${test_target} with JUnit XML output"
        VERBATIM
    )
    add_dependencies(junit ${test_target})
    set_property(GLOBAL APPEND PROPERTY SOLIDSYSLOG_JUNIT_TESTS ${test_target})
endfunction()

# The VxWorks 6.4 tests enrol through vxworks64_add_test rather than
# solidsyslog_add_test, so their XML can go in vxworks64/, which CI reports as
# a block of its own.
get_property(vxworks64_test_targets GLOBAL PROPERTY SOLIDSYSLOG_VXWORKS64_JUNIT_TESTS)
foreach(vxworks64_test_target IN LISTS vxworks64_test_targets)
    register_junit_test(${vxworks64_test_target} vxworks64)
endforeach()

get_property(junit_test_targets GLOBAL PROPERTY SOLIDSYSLOG_JUNIT_TEST_TARGETS)
foreach(junit_test_target IN LISTS junit_test_targets)
    register_junit_test(${junit_test_target})
endforeach()

# POST_BUILD steps run in the order added, so this one runs after every
# enrolled executable has.
add_custom_command(TARGET junit POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        -DFAILURES_DIR=${SOLIDSYSLOG_JUNIT_FAILURES_DIR}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_junit.cmake
    COMMENT "Checking every executable passed"
    VERBATIM
)

# CI builds only --target junit; fail the configure if a test executable is not
# registered with it. SolidSyslogTests is junit's own command.
function(collect_test_executables directory result)
    get_property(targets DIRECTORY ${directory} PROPERTY BUILDSYSTEM_TARGETS)
    set(executables "")
    foreach(target IN LISTS targets)
        get_target_property(type ${target} TYPE)
        if(type STREQUAL "EXECUTABLE")
            list(APPEND executables ${target})
        endif()
    endforeach()
    get_property(subdirectories DIRECTORY ${directory} PROPERTY SUBDIRECTORIES)
    foreach(subdirectory IN LISTS subdirectories)
        collect_test_executables(${subdirectory} nested)
        list(APPEND executables ${nested})
    endforeach()
    set(${result} ${executables} PARENT_SCOPE)
endfunction()

collect_test_executables(${CMAKE_CURRENT_SOURCE_DIR} unregistered_tests)
# Compared against what register_junit_test ran, not junit's dependencies: a
# dependency alone builds a test without running it.
get_property(junit_tests GLOBAL PROPERTY SOLIDSYSLOG_JUNIT_TESTS)
list(REMOVE_ITEM unregistered_tests ${PROJECT_NAME}Tests ${junit_tests})
if(unregistered_tests)
    list(JOIN unregistered_tests ", " unregistered_list)
    message(FATAL_ERROR
        "Test executables not registered for junit, so CI would never run them: "
        "${unregistered_list}. Define a VxWorks 6.4 test with vxworks64_add_test; add "
        "any other to its pack's register_junit_test list in Tests/CMakeLists.txt.")
endif()

# Coverage report: llvm-cov over the raw profiles the `junit` run leaves, with
# MC/DC, and genhtml over the lcov tracefile llvm-cov exports.
# Requires the coverage preset: cmake --preset coverage && cmake --build --preset coverage --target coverage
#
# The report measures what `junit` runs - every registered test executable -
# so a pack whose tests live in their own executable counts the same as one
# tested from SolidSyslogTests. The profiles are cleared before the suite runs,
# so a second `--target coverage` in the same tree measures that run alone.
#
# Tests/Coverage/llvm_cov.cmake does the llvm-cov work and says what it leaves
# where. report/coverage-report/ is genhtml's, dressed as part of the
# documentation site (Tests/Coverage/prolog.html says how), and
# report/mcdc-report/ is llvm-cov's own, which is where each decision's test
# vectors are shown. hooks/coverage_report.py links both.
if(COVERAGE)
    find_program(LLVM_PROFDATA_EXECUTABLE llvm-profdata REQUIRED)
    find_program(LLVM_COV_EXECUTABLE llvm-cov REQUIRED)
    find_program(GENHTML_EXECUTABLE genhtml REQUIRED)

    add_custom_target(coverage-zero
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${SOLIDSYSLOG_PROFRAW_DIR}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${SOLIDSYSLOG_PROFRAW_DIR}
        COMMENT "Clearing the raw coverage profiles"
    )
    add_dependencies(junit coverage-zero)

    # Every executable `junit` runs, so a function's counts are read from the
    # binary that holds it.
    get_property(coverage_tests GLOBAL PROPERTY SOLIDSYSLOG_JUNIT_TESTS)
    set(coverage_objects $<TARGET_FILE:${PROJECT_NAME}Tests>)
    foreach(coverage_test IN LISTS coverage_tests)
        list(APPEND coverage_objects $<TARGET_FILE:${coverage_test}>)
    endforeach()

    add_custom_target(coverage
        COMMAND ${CMAKE_COMMAND}
            -DLLVM_PROFDATA=${LLVM_PROFDATA_EXECUTABLE}
            -DLLVM_COV=${LLVM_COV_EXECUTABLE}
            -DPROFRAW_DIR=${SOLIDSYSLOG_PROFRAW_DIR}
            -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
            -DOUTPUT_DIR=${CMAKE_BINARY_DIR}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/Coverage/llvm_cov.cmake
            ${coverage_objects}
        # --prefix pins the report's layout to the source tree, so a pack's
        # pages are at Platform/<Pack>/Source/ and Core's at Core/Source/,
        # which is where hooks/coverage_report.py links. Without it genhtml
        # strips whatever prefix the tracefile happens to share. The tracefile
        # names no gcov version, so genhtml warns that it is deriving function
        # end lines itself; it does so correctly, and the warning is silenced.
        COMMAND ${GENHTML_EXECUTABLE} ${CMAKE_BINARY_DIR}/coverage.filtered.info
            --output-directory ${CMAKE_BINARY_DIR}/report/coverage-report
            --branch-coverage
            --ignore-errors unsupported
            # A static inline helper in a header is exported once per file
            # that includes it, so genhtml's function figure counts copies no
            # file calls as uncovered functions. llvm-cov's report, on the step
            # summary, has the per-function figure; genhtml shows none.
            --no-function-coverage
            --prefix ${CMAKE_SOURCE_DIR}
            --title SolidSyslog
            --header-title "SolidSyslog coverage report"
            --html-prolog ${CMAKE_SOURCE_DIR}/Tests/Coverage/prolog.html
            --html-epilog ${CMAKE_SOURCE_DIR}/Tests/Coverage/epilog.html
        COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_SOURCE_DIR}/Tests/Coverage/solidsyslog.css
            ${CMAKE_SOURCE_DIR}/docs/assets/images/solidsyslog-cube.svg
            ${CMAKE_BINARY_DIR}/report/coverage-report/
        DEPENDS junit
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Generating the coverage reports in build/coverage/report/"
        VERBATIM
    )
endif()
