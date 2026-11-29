# The Zephyr BDD target.
#
# The repository's root CMakeLists.txt does not reach this directory. It is a
# Zephyr application, configured on its own by Zephyr's build system, which
# supplies the toolchain, the kernel and the board. docs/builds.md has the
# commands.
cmake_minimum_required(VERSION 3.28.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(SolidSyslogBddTargetZephyr LANGUAGES C)

target_sources(app PRIVATE
    main.c
    ../Common/BddTargetLineAssembler.c
)

# SolidSyslogExternC.h, which the shared target sources include, is the one
# header of the library this application reads.
target_include_directories(app PRIVATE
    ../Common
    ../../../Core/Interface
)

# The project's own sources are held to the warnings the other targets' are,
# as errors. -Wpedantic is left out, because Zephyr's headers use GNU
# extensions.
target_compile_options(app PRIVATE -Wall -Wextra -Werror)
