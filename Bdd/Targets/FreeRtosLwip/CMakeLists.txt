# FreeRTOS + lwIP (Raw API, NO_SYS=0) BDD target ELF.
#
# A runnable BDD target: the board's lwIP netif, tcpip_init + a static IP, and
# the SolidSyslog pipeline reaching the syslog-ng oracle. Selected via
# SOLIDSYSLOG_BDD_TARGET=FREERTOS_LWIP, with zero dependency on
# Platform/PlusTcp / FreeRTOS-Plus-TCP.
#
# Source layout mirrors Bdd/Targets/FreeRtos/CMakeLists.txt: upstream
# FreeRTOS-Kernel + lwIP-core + lwIP-api + the contrib FreeRTOS sys_arch + the
# board's third-party Ethernet driver compile into a separate OBJECT library
# (`solid_syslog_freertos_lwip_upstream`) under a relaxed warning set; our own
# code (main.c, the board's startup, console, disk and netif, the
# Platform/LwipRaw + Platform/FreeRtos adapters, and the shared BddTarget
# sources) stays in the executable under the strict project warning bar.

# What belongs to the board - see Bdd/Targets/Boards/Board.cmake.
include(${CMAKE_SOURCE_DIR}/Bdd/Targets/Boards/Board.cmake)

# The upstream trees this target wires - see Bdd/Targets/Common/UpstreamTrees.cmake.
solidsyslog_bdd_upstream(FREERTOS_KERNEL_PATH SOLIDSYSLOG_FREERTOS_KERNEL_PATH /opt/freertos/kernel)
solidsyslog_bdd_upstream(LWIP_DIR SOLIDSYSLOG_LWIP_PATH /opt/lwip)
solidsyslog_bdd_upstream(MBEDTLS_SOURCE_DIR SOLIDSYSLOG_MBEDTLS_DIR /opt/mbedtls PROBE CMakeLists.txt)
solidsyslog_bdd_upstream(FATFS_PATH SOLIDSYSLOG_FATFS_PATH /opt/fatfs)

# lwIP's arch/cc.h is shared with the other lwIP BDD target, so it lives under
# Bdd/Targets/Common/lwip/ rather than in either target's own directory.
set(LWIP_SHARED_DIR "${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/lwip")

# Stage the upstream FatFs source pack alongside our integrator ffconf.h
# (shared with the Plus-TCP target - Bdd/Targets/Common/ffconf.h) in the
# build dir. FatFs's ff.h does `#include "ffconf.h"` and GCC's `""` lookup
# checks the source file's own directory first, so colocating them is the
# only way our integrator config wins over upstream's sample. Same pattern
# as Bdd/Targets/FreeRtos/CMakeLists.txt.
set(FATFS_STAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/fatfs")
configure_file(${FATFS_PATH}/source/ff.c     ${FATFS_STAGE_DIR}/ff.c     COPYONLY)
configure_file(${FATFS_PATH}/source/ff.h     ${FATFS_STAGE_DIR}/ff.h     COPYONLY)
configure_file(${FATFS_PATH}/source/diskio.h ${FATFS_STAGE_DIR}/diskio.h COPYONLY)
configure_file(${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/ffconf.h ${FATFS_STAGE_DIR}/ffconf.h COPYONLY)

# lwIP ships its source lists as *_SRCS variables via Filelists.cmake. For
# NO_SYS=0 we consume the IPv4 core set plus the api/ set (tcpip.c, api_lib,
# api_msg...) - the tcpip thread, timeouts, and tcpip_callback marshal hop
# live there. The IPv6 core set joins them only in the dual-stack build below.
include(${LWIP_DIR}/src/Filelists.cmake)

# --- The address families ---------------------------------------------------
#
# One target, two reaches: IPv4 alone by default, and IPv4 with IPv6 where the
# configure sets SOLIDSYSLOG_BDD_ADDRESSING to DUAL_STACK (the
# freertos-cross-lwip-dualstack preset). The pack's classes are the same in
# both, so the wiring in main.c does not change. Each branch says which of our
# sources gives the interface its addresses, which upstream it compiles beyond
# the IPv4 core, and what the stack and our code are defined with - lwipopts.h
# reads BDD_TARGET_LWIP_IPV6.
if(SOLIDSYSLOG_BDD_ADDRESSING STREQUAL "DUAL_STACK")
    set(BDD_ADDRESSING_SOURCES ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetLwipAddresses_DualStack.c)
    set(BDD_ADDRESSING_UPSTREAM_SOURCES ${lwipcore6_SRCS})
    set(BDD_ADDRESSING_DEFINITIONS BDD_TARGET_LWIP_IPV6=1)
else()
    set(BDD_ADDRESSING_SOURCES ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetLwipAddresses_Ipv4.c)
    set(BDD_ADDRESSING_UPSTREAM_SOURCES "")
    set(BDD_ADDRESSING_DEFINITIONS "")
endif()

set(LWIP_CONTRIB_FREERTOS_DIR "${LWIP_DIR}/contrib/ports/freertos")

set(FREERTOS_PORT_DIR "${FREERTOS_KERNEL_PATH}/portable/${BDD_BOARD_FREERTOS_PORT}")

# --- Upstream OBJECT library --------------------------------------------------
#
# FreeRTOS kernel + lwIP IPv4 core + lwIP api (tcpip thread) + the contrib
# FreeRTOS sys_arch + the board's third-party Ethernet driver, compiled with the
# relaxed warning set those upstream / third-party sources require. The
# executable consumes the objects via $<TARGET_OBJECTS:...> so the relaxations
# don't leak into project code.

add_library(solid_syslog_freertos_lwip_upstream OBJECT
    ${FREERTOS_KERNEL_PATH}/tasks.c
    ${FREERTOS_KERNEL_PATH}/queue.c
    ${FREERTOS_KERNEL_PATH}/list.c
    ${FREERTOS_KERNEL_PATH}/timers.c
    ${FREERTOS_KERNEL_PATH}/event_groups.c
    ${FREERTOS_PORT_DIR}/port.c
    ${FREERTOS_KERNEL_PATH}/portable/MemMang/heap_4.c
    ${lwipcore_SRCS}
    ${lwipcore4_SRCS}
    ${BDD_ADDRESSING_UPSTREAM_SOURCES}
    ${lwipapi_SRCS}
    # etharp (in core4) emits ARP frames via ethernet_output/ethbroadcast/
    # ethzero from netif/ethernet.c - pull that one netif source in (but not
    # bridgeif/slipif from lwipnetif_SRCS, which this target has no use for).
    ${LWIP_DIR}/src/netif/ethernet.c
    # lwIP FreeRTOS OS-abstraction port (sys_mutex/sem/mbox/thread) - required
    # for NO_SYS=0.
    ${LWIP_CONTRIB_FREERTOS_DIR}/sys_arch.c
    # The board's third-party Ethernet controller driver. Our netif over it
    # stays in the executable under the strict bar; this sits under the
    # relaxations.
    ${BDD_BOARD_LWIP_UPSTREAM_SOURCES}
    # The board vendor's own sources, where it has a vendor layer.
    ${BDD_BOARD_UPSTREAM_SOURCES}
    # FatFs upstream (R0.16) + our shared integrator ffsystem.c - same
    # relaxed-warnings treatment as the Plus-TCP target (ff.c inherits FatFs's
    # sign-conversion / typedef-via-BYTE patterns). ff.c is staged so its
    # `#include "ff.h"` / "ffconf.h" resolve to our integrator config.
    ${FATFS_STAGE_DIR}/ff.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/ffsystem.c
)

target_compile_options(solid_syslog_freertos_lwip_upstream PRIVATE
    ${BDD_BOARD_ARCH_FLAGS}
    -ffunction-sections
    -fdata-sections
    -fno-common
    # FreeRTOS-Kernel + lwIP + the Arm driver use non-prototype declarations,
    # type-narrowing constructs, sign-conversion patterns, and shadowed locals
    # that trip our strict host warnings. Scoped to this OBJECT library so the
    # relaxations never reach project code.
    -Wno-unused-parameter
    -Wno-unused-but-set-variable
    -Wno-implicit-fallthrough
    -Wno-array-bounds
    -Wno-conversion
    -Wno-sign-conversion
    -Wno-shadow
    -Wno-pedantic
)

target_compile_definitions(solid_syslog_freertos_lwip_upstream PRIVATE
    ${BDD_BOARD_DEFINITIONS}
    ${BDD_ADDRESSING_DEFINITIONS}
)

target_include_directories(solid_syslog_freertos_lwip_upstream PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}                       # FreeRTOSConfig.h, lwipopts.h
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common            # BddTargetBoard.h, which FreeRTOSConfig.h's assertion calls
    ${BDD_BOARD_INCLUDES}                             # the device facts FreeRTOSConfig.h reads
    ${BDD_BOARD_SYSTEM_INCLUDES}                      # the board vendor's headers
    ${LWIP_SHARED_DIR}                                 # arch/cc.h
    ${BDD_BOARD_LWIP_INCLUDES}                        # the controller driver's headers
    ${FREERTOS_KERNEL_PATH}/include
    ${FREERTOS_PORT_DIR}                              # portmacro.h
    ${LWIP_DIR}/src/include
    ${LWIP_CONTRIB_FREERTOS_DIR}/include              # arch/sys_arch.h
    ${FATFS_STAGE_DIR}                                # ff.h, diskio.h + integrator ffconf.h colocated
)

# --- mbedTLS upstream as a subproject ----------------------------------------
#
# Same pattern as Bdd/Targets/FreeRtos/CMakeLists.txt: bring mbedTLS in via
# add_subdirectory(EXCLUDE_FROM_ALL), force-disable its programs/tests, and
# strip our strict warning surface from the upstream targets so a future
# mbedTLS bump doesn't break our build for diagnostic reasons. clang-tidy /
# cppcheck are also disabled per-target - they would otherwise apply our
# .clang-tidy ruleset to upstream code.
set(ENABLE_PROGRAMS OFF CACHE BOOL "Disable mbedTLS demo programs in our build" FORCE)
set(ENABLE_TESTING OFF CACHE BOOL "Disable mbedTLS upstream tests in our build" FORCE)
set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "Upstream mbedTLS warnings are not errors in our build" FORCE)
add_subdirectory(${MBEDTLS_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/_mbedtls EXCLUDE_FROM_ALL)

# MBEDTLS_USER_CONFIG_FILE is consumed by mbedTLS's headers via `#include`,
# so the macro value must be a quoted C string literal. CMake-quote with
# `\"` to survive the shell -> compiler hop.
set(MBEDTLS_USER_CONFIG_HEADER
    "\"${CMAKE_CURRENT_SOURCE_DIR}/mbedtls_user_config.h\""
)

foreach(_mbedtls_upstream_target IN ITEMS mbedtls mbedx509 mbedcrypto everest p256m)
    if(TARGET ${_mbedtls_upstream_target})
        # -fomit-frame-pointer: on a core with the DSP extension mbedTLS's
        # bignum multiply is inline assembler that needs every low register,
        # and an unoptimised build otherwise reserves one as frame pointer.
        target_compile_options(${_mbedtls_upstream_target} PRIVATE -w -fomit-frame-pointer)
        target_compile_definitions(${_mbedtls_upstream_target} PRIVATE
            MBEDTLS_USER_CONFIG_FILE=${MBEDTLS_USER_CONFIG_HEADER}
        )
        set_target_properties(${_mbedtls_upstream_target} PROPERTIES
            C_CLANG_TIDY ""
            CXX_CLANG_TIDY ""
            C_CPPCHECK ""
            CXX_CPPCHECK ""
        )
    endif()
endforeach()

# --- Bake demo PEMs into the ELF -------------------------------------------
#
# QEMU has no path to the host filesystem, and the integrator config disables
# MBEDTLS_FS_IO, so the demo CA + client identity travel as `static const`
# arrays in rodata. xxd -i emits the array shape we want; mbedTLS's PEM parser
# additionally requires a NUL-terminated input, which the wrapper TU adds at
# parse time by copying into a +1-sized buffer (cheaper than a shell pipeline
# to append the NUL at bake time, and keeps this CMake step simple).

set(BAKED_PEMS_DIR "${CMAKE_CURRENT_BINARY_DIR}/baked_pems")
file(MAKE_DIRECTORY ${BAKED_PEMS_DIR})

function(bake_pem_into_header input_pem output_header symbol)
    add_custom_command(
        OUTPUT ${output_header}
        COMMAND bash -c "xxd -i -n '${symbol}' '${input_pem}' > '${output_header}'"
        DEPENDS ${input_pem}
        COMMENT "Baking ${input_pem} -> ${output_header}"
        VERBATIM
    )
endfunction()

bake_pem_into_header(
    ${CMAKE_SOURCE_DIR}/Bdd/syslog-ng/tls/ca.pem
    ${BAKED_PEMS_DIR}/BddBakedCaPem.h
    bdd_baked_ca_pem
)
# The authority a scenario rotates to, and the one that signs the certificates a
# peer-refusal cell expects to be refused. Baked like the rest: this target has
# no filesystem to read one from.
bake_pem_into_header(
    ${CMAKE_SOURCE_DIR}/Bdd/syslog-ng/tls/ca-b.pem
    ${BAKED_PEMS_DIR}/BddBakedCaBPem.h
    bdd_baked_ca_b_pem
)
bake_pem_into_header(
    ${CMAKE_SOURCE_DIR}/Bdd/syslog-ng/tls/client.pem
    ${BAKED_PEMS_DIR}/BddBakedClientCertPem.h
    bdd_baked_client_cert_pem
)
bake_pem_into_header(
    ${CMAKE_SOURCE_DIR}/Bdd/syslog-ng/tls/client.key
    ${BAKED_PEMS_DIR}/BddBakedClientKeyPem.h
    bdd_baked_client_key_pem
)

set(BAKED_PEM_HEADERS
    ${BAKED_PEMS_DIR}/BddBakedCaPem.h
    ${BAKED_PEMS_DIR}/BddBakedCaBPem.h
    ${BAKED_PEMS_DIR}/BddBakedClientCertPem.h
    ${BAKED_PEMS_DIR}/BddBakedClientKeyPem.h
)

# --- Executable ---------------------------------------------------------------
#
# Project code only. Inherits the full project warning set from the top-level
# CMakeLists.txt - no -Wno-* relaxations here.

add_executable(SolidSyslogBddTargetLwip
    main.c
    ${BDD_ADDRESSING_SOURCES}
    ${BDD_BOARD_PROJECT_SOURCES}
    ${BDD_BOARD_DISK_PROJECT_SOURCES}                 # the sector disk under FatFs
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/Syscalls.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetFreeRtosKernelHooks.c
    ${BDD_BOARD_LWIP_PROJECT_SOURCES}
    # SolidSyslog platform adapters arrive via the SolidSyslog::* pack umbrellas
    # linked below: LwipRaw (Address/Datagram/TcpStream/
    # Resolver/DnsResolver/Marshal; the unused numeric resolver dead-strips),
    # FreeRtos (Mutex +
    # SysUpTime), MbedTls (TLS Stream + HMAC/AES-GCM policies), FatFs (file
    # adapter). diskio.c is the FatFs media glue over the board's disk.
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/diskio.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetErrorText.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetFatFsMount.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetRtosPipeline.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetSecurityPolicy_MbedTls.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetKey.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetMessageSettings.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetOsPrimitives_FreeRtos.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetClock.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetCustomSd.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetInteractive.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetIps.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetLanguage.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetMtlsConfig.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetSharedTlsSlot.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetSwitchConfig.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetBlockFiles.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetStoreSettings.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetMbedTlsCredentials.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTlsConfig.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTlsInnerStream_LwipRawTcp.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTlsSender_MbedTls.c
    ${BAKED_PEM_HEADERS}
    $<TARGET_OBJECTS:solid_syslog_freertos_lwip_upstream>
)

set_target_properties(SolidSyslogBddTargetLwip PROPERTIES SUFFIX ".elf")

target_compile_options(SolidSyslogBddTargetLwip PRIVATE
    ${BDD_BOARD_ARCH_FLAGS}
    -ffunction-sections
    -fdata-sections
    -fno-common
)

target_include_directories(SolidSyslogBddTargetLwip PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}                       # FreeRTOSConfig.h, lwipopts.h
    ${LWIP_SHARED_DIR}                                 # arch/cc.h
    ${BDD_BOARD_LWIP_INCLUDES}                        # the controller driver's headers
    ${BDD_BOARD_INCLUDES}                             # the device facts FreeRTOSConfig.h reads
    ${CMAKE_SOURCE_DIR}/Core/Interface                # SolidSyslog*.h
    ${CMAKE_SOURCE_DIR}/Core/Source                   # internal headers consumed by adapters
    # Platform/{LwipRaw,FreeRtos,MbedTls,FatFs}/{Interface,Source} include dirs
    # arrive transitively from the SolidSyslog::* pack umbrellas linked below.
    ${FATFS_STAGE_DIR}                                # ff.h, diskio.h + integrator ffconf.h colocated
    ${BAKED_PEMS_DIR}                                 # BddBaked*.h (xxd -i output)
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common            # BddTargetInteractive.h, BddTargetSwitchConfig.h...
    ${FREERTOS_KERNEL_PATH}/include
    ${FREERTOS_PORT_DIR}                              # portmacro.h
    ${LWIP_DIR}/src/include
    ${LWIP_CONTRIB_FREERTOS_DIR}/include              # arch/sys_arch.h (via lwip/sys.h)
)
target_include_directories(SolidSyslogBddTargetLwip SYSTEM PRIVATE
    ${BDD_BOARD_SYSTEM_INCLUDES}                      # the board vendor's headers
)

target_link_libraries(SolidSyslogBddTargetLwip PRIVATE
    ${PROJECT_NAME}                                   # libSolidSyslog.a (cross-compiled)
    SolidSyslog::LwipRaw                              # lwIP Raw adapters (DNS resolver needs LWIP_DNS=1)
    SolidSyslog::FreeRtos                             # Mutex + SysUpTime adapters (sources)
    SolidSyslog::MbedTls                              # TLS Stream + HMAC/AES-GCM policy adapters (sources)
    SolidSyslog::FatFs                                # FatFs file adapter (sources)
    mbedtls mbedx509 mbedcrypto                       # mbedTLS upstream (subproject, cross-compiled)
)

# Platform/MbedTls/Source/*.c include <mbedtls/ssl.h>; they MUST see the same
# user config as the mbedTLS library itself, otherwise struct sizes and the
# enabled-feature bitset diverge between the consumer and the library.
# The wall clock this target hands mbedTLS is seeded at configure time: the
# board has no RTC and no libc time() behind a syscall, and certificate
# validity only asks which side of a window the device is on. It drifts forward
# from the configure instant, which the ten-year test material absorbs.
string(TIMESTAMP SOLIDSYSLOG_BDD_BUILD_EPOCH "%s" UTC)

target_compile_definitions(SolidSyslogBddTargetLwip PRIVATE
    ${BDD_BOARD_DEFINITIONS}
    ${BDD_ADDRESSING_DEFINITIONS}
    MBEDTLS_USER_CONFIG_FILE=${MBEDTLS_USER_CONFIG_HEADER}
    BDD_TARGET_BUILD_EPOCH=${SOLIDSYSLOG_BDD_BUILD_EPOCH}
)

# -Werror stops at the compiler, so the linker's warnings are made fatal here.
# The one nosys.specs raises says a libc call refers to a stub that always
# fails. The linker raises it on the reference, before --gc-sections has run,
# so it can name code that is not in the image.
target_link_options(SolidSyslogBddTargetLwip PRIVATE
    ${BDD_BOARD_ARCH_FLAGS}
    -T${BDD_BOARD_LINKER_SCRIPT}
    --specs=nano.specs
    --specs=nosys.specs
    -Wl,--fatal-warnings
    -Wl,--gc-sections
    -Wl,-Map=$<TARGET_FILE:SolidSyslogBddTargetLwip>.map
)

set_target_properties(SolidSyslogBddTargetLwip PROPERTIES
    LINK_DEPENDS ${BDD_BOARD_LINKER_SCRIPT})
