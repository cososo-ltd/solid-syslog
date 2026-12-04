# The Zephyr BDD target.
#
# The repository's root CMakeLists.txt does not reach this directory. It is a
# Zephyr application, configured on its own by Zephyr's build system, which
# supplies the toolchain, the kernel and the board. docs/builds.md has the
# commands.
cmake_minimum_required(VERSION 3.28.0)

# SolidSyslog reaches this application as a Zephyr module, named by path.
list(APPEND EXTRA_ZEPHYR_MODULES ${CMAKE_CURRENT_LIST_DIR}/../../..)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(SolidSyslogBddTargetZephyr LANGUAGES C)

# The pipeline the RTOS targets share, with Zephyr behind each of its seams.
target_sources(app PRIVATE
    main.c
    BddTargetBoard.c
    BddTargetBoardClock.c
    BddTargetDisk.c
    BddTargetStore.c
    Stdio.c
    ../Common/BddTargetBlockFiles.c
    ../Common/BddTargetCustomSd.c
    ../Common/BddTargetErrorText.c
    ../Common/BddTargetRtosPipeline.c
    ../Common/BddTargetInteractive.c
    ../Common/BddTargetIps.c
    ../Common/BddTargetKey.c
    ../Common/BddTargetLanguage.c
    ../Common/BddTargetMessageSettings.c
    ../Common/BddTargetOsPrimitives_Zephyr.c
    ../Common/BddTargetSecurityPolicy_Zephyr.c
    ../Common/BddTargetStoreSettings.c
    ../Common/BddTargetSwitchConfig.c
    ../Common/BddTargetTlsConfig.c
    ../Common/BddTargetTlsSender_Unavailable.c
)

target_include_directories(app PRIVATE ../Common)

# The store's files are under the mount point BddTargetStore names.
target_compile_definitions(app PRIVATE BDD_TARGET_STORE_PATH_PREFIX="/lfs/STORE")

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
