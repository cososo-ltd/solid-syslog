# The Zephyr BDD target.
#
# The repository's root CMakeLists.txt does not reach this directory. It is a
# Zephyr application, configured on its own by Zephyr's build system, which
# supplies the toolchain, the kernel and the board. docs/builds.md has the
# commands.
cmake_minimum_required(VERSION 3.28.0)

# SolidSyslog reaches this application as a Zephyr module, named by path.
list(APPEND EXTRA_ZEPHYR_MODULES ${CMAKE_CURRENT_LIST_DIR}/../../..)

# The board's addresses and the collector's, and the banner of a board with
# no emulator.
include(${CMAKE_CURRENT_LIST_DIR}/NetworkedBoard.cmake)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(SolidSyslogBddTargetZephyr LANGUAGES C)

# The pipeline the RTOS targets share, with Zephyr behind each of its seams.
target_sources(app PRIVATE
    main.c
    BddTargetBoard.c
    BddTargetLink.c
    BddTargetNorFlashPart.c
    BddTargetStore.c
    Stdio.c
    ../Common/BddTargetBlockFiles.c
    ../Common/BddTargetCountingNorFlash.c
    ../Common/BddTargetCustomSd.c
    ../Common/BddTargetErrorText.c
    ../Common/BddTargetRtosPipeline.c
    ../Common/BddTargetInteractive.c
    ../Common/BddTargetIps.c
    ../Common/BddTargetKey.c
    ../Common/BddTargetLanguage.c
    ../Common/BddTargetMessageSettings.c
    ../Common/BddTargetMtlsConfig.c
    ../Common/BddTargetNorFlashStore.c
    ../Common/BddTargetOsPrimitives_Zephyr.c
    ../Common/BddTargetSecurityPolicy_Zephyr.c
    ../Common/BddTargetSharedTlsSlot.c
    ../Common/BddTargetStoreSettings.c
    ../Common/BddTargetSwitchConfig.c
    ../Common/BddTargetTlsConfig.c
    ../Common/BddTargetTlsSender_Zephyr.c
)

target_include_directories(app PRIVATE ../Common)
target_compile_definitions(app PRIVATE BDD_TARGET_COLLECTOR_HOST="${bdd_collector_host}")

# What differs from board to board is a whole file, chosen by what the board's
# configuration builds in. Under an emulator a run ends through semihosting,
# and the store's disk is a file on the host reached the same way. A board
# with neither starts a run with a banner and ends it with a line on its
# console, has no medium for a store, and is cabled to a network on which it
# finds the collector before it shows its prompt.
if(CONFIG_SEMIHOST)
    target_sources(app PRIVATE BddTargetBoardRun_Semihosting.c BddTargetDisk.c BddTargetFileStore_Disk.c)
else()
    target_sources(app PRIVATE BddTargetBoardRun_Console.c BddTargetFileStore_Media.c BddTargetCollectorWarmUp.c)
    bdd_zephyr_board_banner(ZEPHYR)
endif()

# The isolated caller is a thread in user mode. A build without user mode
# has the channel and no isolation.
if(CONFIG_USERSPACE)
    target_sources(app PRIVATE BddTargetIsolatedCaller_UserMode.c)
else()
    target_sources(app PRIVATE BddTargetIsolatedCaller_NoUserMode.c)
endif()

# A board with a real-time clock keeps the time through a reset.
if(CONFIG_RTC)
    target_sources(app PRIVATE BddTargetBoardClock_Rtc.c)
else()
    target_sources(app PRIVATE BddTargetBoardClock_System.c)
endif()

# The target has no filesystem to read the test credentials from, so each is
# baked into the image as a byte array.
set(baked_pems_dir ${CMAKE_CURRENT_BINARY_DIR}/baked_pems)
function(bake_pem_into_header input_pem output_header symbol)
    file(READ ${input_pem} pem_hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," pem_bytes "${pem_hex}")
    file(WRITE ${baked_pems_dir}/${output_header}
        "static const unsigned char ${symbol}[] = {${pem_bytes}};\n")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${input_pem})
endfunction()
set(tls_dir ${CMAKE_CURRENT_LIST_DIR}/../../syslog-ng/tls)
bake_pem_into_header(${tls_dir}/ca.pem BddBakedCaPem.h bdd_baked_ca_pem)
bake_pem_into_header(${tls_dir}/ca-b.pem BddBakedCaBPem.h bdd_baked_ca_b_pem)
bake_pem_into_header(${tls_dir}/client.pem BddBakedClientCertPem.h bdd_baked_client_cert_pem)
bake_pem_into_header(${tls_dir}/client.key BddBakedClientKeyPem.h bdd_baked_client_key_pem)
target_include_directories(app PRIVATE ${baked_pems_dir})

# The store's files are under a mount point BddTargetStore names. A board with
# media of its own keeps them on its card unless the run names another path.
if(CONFIG_SEMIHOST)
    target_compile_definitions(app PRIVATE BDD_TARGET_STORE_PATH_PREFIX="/lfs/STORE")
else()
    target_compile_definitions(app PRIVATE BDD_TARGET_STORE_PATH_PREFIX="/SD:/STORE")
endif()

# The harness reads the message size the target was built with from this
# mirror, as it does for every target. The root build writes it for the others.
set(SOLIDSYSLOG_BDD_MAX_MESSAGE_SIZE ${CONFIG_SOLIDSYSLOG_MAX_MESSAGE_SIZE})
configure_file(
    ${CMAKE_CURRENT_LIST_DIR}/../../features/steps/solidsyslog_tunables.py.in
    ${CMAKE_CURRENT_LIST_DIR}/../../features/steps/solidsyslog_tunables.py
    @ONLY
)

# The project's own sources are held to the warnings the other targets' are,
# as errors. -Wpedantic is left out, because Zephyr's headers use GNU
# extensions.
target_compile_options(app PRIVATE -Wall -Wextra -Werror)

# What this build compiled against, in the record every lane uploads beside its
# results. The root build writes it for the other targets. Zephyr's version is
# read from the VERSION file of the tree the build resolved.
include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/VersionRecord.cmake)
find_package(Git QUIET)
file(STRINGS ${ZEPHYR_BASE}/VERSION zephyr_version_lines REGEX "^(VERSION_MAJOR|VERSION_MINOR|PATCHLEVEL) = [0-9]+$")
list(TRANSFORM zephyr_version_lines REPLACE "^.* = " "")
list(JOIN zephyr_version_lines "." zephyr_version)
solidsyslog_tree_revision(zephyr_tag zephyr_commit ${ZEPHYR_BASE})
solidsyslog_json_upstream(zephyr_upstream "ZEPHYR_BASE" "${ZEPHYR_BASE}" "${zephyr_version}" "${zephyr_tag}" "${zephyr_commit}")
solidsyslog_write_version_record_of("Zephyr" "\"Zephyr\": [${zephyr_upstream}]" "ZEPHYR")
