# The Zephyr BDD target whose logger the Zephyr pack creates from Kconfig.
#
# A Zephyr application, as ../Zephyr is: the repository's root CMakeLists.txt
# does not reach this directory. docs/builds.md has the commands.
cmake_minimum_required(VERSION 3.28.0)

# SolidSyslog reaches this application as a Zephyr module, named by path.
list(APPEND EXTRA_ZEPHYR_MODULES ${CMAKE_CURRENT_LIST_DIR}/../../..)

# The board's addresses and the collector's, and the banner of a board with
# no emulator, as for the Zephyr BDD target.
include(${CMAKE_CURRENT_LIST_DIR}/../Zephyr/NetworkedBoard.cmake)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(SolidSyslogBddTargetZephyrLogger LANGUAGES C)

# The console the BDD targets share, and the Zephyr target's board seam. There
# is no pipeline: prj.conf is the wiring.
target_sources(app PRIVATE
    main.c
    BddTargetLoggerCollector.c
    BddTargetLoggerKey.c
    BddTargetLoggerKey_None.c
    BddTargetLoggerKeyAttributes_AesGcm.c
    BddTargetLoggerKeyAttributes_HmacSha256.c
    ../Zephyr/BddTargetBoard.c
    ../Common/BddTargetCustomSd.c
    ../Common/BddTargetErrorText.c
    ../Common/BddTargetInteractive.c
    ../Common/BddTargetMessageSettings.c
    ../Common/BddTargetOsPrimitives_Zephyr.c
)

target_include_directories(app PRIVATE ../Common ../Zephyr)
target_compile_definitions(app PRIVATE BDD_TARGET_COLLECTOR_HOST="${bdd_collector_host}")

# How a run ends and where stdio goes are the board's. native_sim is a program
# of the host, with the host's C library. Under an emulator a run ends through
# semihosting. A board with neither starts a run with a banner, naming the
# image by the store it keeps, and ends it with a line on its console; it is
# cabled to a network, reports each change in its link, and finds the
# collector before it shows its prompt.
if(CONFIG_ARCH_POSIX)
    target_sources(app PRIVATE
        ../Zephyr/BddTargetBoardRun_NativeSim.c
        ../Zephyr/Stdio_NativeSim.c
    )
    # fopencookie is glibc's own.
    set_source_files_properties(../Zephyr/Stdio_NativeSim.c PROPERTIES COMPILE_DEFINITIONS _GNU_SOURCE)
elseif(CONFIG_SEMIHOST)
    target_sources(app PRIVATE
        ../Zephyr/BddTargetBoardRun_Semihosting.c
        ../Zephyr/Stdio.c
    )
else()
    target_sources(app PRIVATE
        ../Zephyr/BddTargetBoardRun_Console.c
        ../Zephyr/BddTargetCollectorWarmUp.c
        ../Zephyr/BddTargetLink.c
        ../Zephyr/Stdio.c
    )
    if(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FLASH)
        bdd_zephyr_board_banner(ZEPHYR_LOGGER_FLASH)
    else()
        bdd_zephyr_board_banner(ZEPHYR_LOGGER)
    endif()
endif()

# A board with a real-time clock keeps the time through a reset.
if(CONFIG_RTC)
    target_sources(app PRIVATE ../Zephyr/BddTargetBoardClock_Rtc.c)
else()
    target_sources(app PRIVATE ../Zephyr/BddTargetBoardClock_System.c)
endif()

# The volume of a store in files is a whole file, chosen by what Kconfig
# builds in. Under an emulator it is a disk the host holds, and on native_sim
# a partition of the simulated flash.
if(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FILES AND CONFIG_ARCH_POSIX)
    target_sources(app PRIVATE BddTargetLoggerVolume_Partition.c)
elseif(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FILES)
    target_sources(app PRIVATE
        BddTargetLoggerVolume_Disk.c
        ../Zephyr/BddTargetDisk.c
        ../Zephyr/BddTargetFileStore_Disk.c
    )
else()
    target_sources(app PRIVATE BddTargetLoggerVolume_None.c)
endif()

# A board's media survive the reset that starts each scenario, so the harness
# wipes them before each that uses a store. Only a store directly on a flash
# partition has media of the application's to wipe.
if(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_STORE_FLASH)
    target_sources(app PRIVATE BddTargetLoggerMedia_Flash.c)
else()
    target_sources(app PRIVATE BddTargetLoggerMedia_None.c)
endif()

# The test credentials of a TLS image. The target has no filesystem to read
# them from, so each is baked into the image as a byte array.
set(baked_pems_dir ${CMAKE_CURRENT_BINARY_DIR}/baked_pems)
function(bake_pem_into_header input_pem output_header symbol)
    file(READ ${input_pem} pem_hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," pem_bytes "${pem_hex}")
    file(WRITE ${baked_pems_dir}/${output_header}
        "static const unsigned char ${symbol}[] = {${pem_bytes}};\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${input_pem})
endfunction()
set(tls_dir ${CMAKE_CURRENT_LIST_DIR}/../../syslog-ng/tls)
if(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS)
    bake_pem_into_header(${tls_dir}/ca.pem BddBakedCaPem.h bdd_baked_ca_pem)
    target_sources(app PRIVATE BddTargetLoggerTls.c)
    target_include_directories(app PRIVATE ${baked_pems_dir})
else()
    target_sources(app PRIVATE BddTargetLoggerTls_None.c)
endif()
if(CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_TAG_COUNT EQUAL 2)
    bake_pem_into_header(${tls_dir}/client.pem BddBakedClientCertPem.h bdd_baked_client_cert_pem)
    bake_pem_into_header(${tls_dir}/client.key BddBakedClientKeyPem.h bdd_baked_client_key_pem)
    target_sources(app PRIVATE BddTargetLoggerTlsClient.c)
else()
    target_sources(app PRIVATE BddTargetLoggerTlsClient_None.c)
endif()

# The harness reads the message size the target was built with from this
# mirror, as it does for every target.
set(SOLIDSYSLOG_BDD_MAX_MESSAGE_SIZE ${CONFIG_SOLIDSYSLOG_MAX_MESSAGE_SIZE})
configure_file(
    ${CMAKE_CURRENT_LIST_DIR}/../../features/steps/solidsyslog_tunables.py.in
    ${CMAKE_CURRENT_LIST_DIR}/../../features/steps/solidsyslog_tunables.py
    @ONLY
)

# -Wpedantic is left out, because Zephyr's headers use GNU extensions.
target_compile_options(app PRIVATE -Wall -Wextra -Werror)

# What this build compiled against, in the record every lane uploads beside its
# results.
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/VersionRecord.cmake)
find_package(Git QUIET)
file(STRINGS ${ZEPHYR_BASE}/VERSION zephyr_version_lines REGEX "^(VERSION_MAJOR|VERSION_MINOR|PATCHLEVEL) = [0-9]+$")
list(TRANSFORM zephyr_version_lines REPLACE "^.* = " "")
list(JOIN zephyr_version_lines "." zephyr_version)
solidsyslog_tree_revision(zephyr_tag zephyr_commit ${ZEPHYR_BASE})
solidsyslog_json_upstream(zephyr_upstream "ZEPHYR_BASE" "${ZEPHYR_BASE}" "${zephyr_version}" "${zephyr_tag}" "${zephyr_commit}")
solidsyslog_write_version_record_of("Zephyr" "\"Zephyr\": [${zephyr_upstream}]" "ZEPHYR")
