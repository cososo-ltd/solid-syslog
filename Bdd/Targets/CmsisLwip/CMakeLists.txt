# CMSIS-RTOS2 + lwIP BDD target ELF.
#
# Its own code speaks CMSIS-RTOS2, not the kernel underneath: the OS pack is
# CmsisRtos, and everything kernel-specific - the kernel sources, its config
# header, its application hooks and the RTOS2 wrapper - sits in
# Kernel/FreeRtos/ or is named from its Kernel.cmake. A second kernel is a sibling directory there and a one-line
# change to the include below. What still calls the kernel directly is the lwIP
# port layer and the Ethernet driver, which sit beneath the wrapper.
#
# Source layout mirrors Bdd/Targets/FreeRtosLwip/CMakeLists.txt: upstream
# FreeRTOS-Kernel + lwIP-core + lwIP-api + the contrib FreeRTOS sys_arch + the
# board's third-party Ethernet driver compile into a separate OBJECT library
# (`solid_syslog_cmsis_lwip_upstream`) under a relaxed warning set; our own code
# (main.c, the board's startup, console, disk and netif, the platform adapters
# and the shared BddTarget sources) stays in the executable under the strict
# project warning bar.

# What belongs to the board - see Bdd/Targets/Boards/Board.cmake. First, because
# the kernel half below takes its port from it.
include(${CMAKE_SOURCE_DIR}/Bdd/Targets/Boards/Board.cmake)

# The kernel half: sources, include dirs and application hooks. Swapping
# kernels is changing this one path.
include(${CMAKE_CURRENT_SOURCE_DIR}/Kernel/FreeRtos/Kernel.cmake)

# Shared between the lwIP targets - see Bdd/Targets/Common/lwip/.
set(LWIP_SHARED_DIR "${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/lwip")

# The upstream trees this target wires, beyond the kernel's - see
# Bdd/Targets/Common/UpstreamTrees.cmake.
solidsyslog_bdd_upstream(LWIP_DIR SOLIDSYSLOG_LWIP_PATH /opt/lwip)

# --- The store ---------------------------------------------------------------
#
# One target, two stores: files on LittleFS by default, and the board's NOR
# flash with no filesystem where the configure asks for CMSIS_LWIP_NOR_FLASH.
# Each branch says which upstream it compiles, which of our sources fill the
# store half of the pipeline's seam, and what the executable links.
if(SOLIDSYSLOG_BDD_TARGET STREQUAL "CMSIS_LWIP_NOR_FLASH")
    set(BDD_STORE_UPSTREAM_SOURCES "")
    set(BDD_STORE_UPSTREAM_INCLUDES "")
    # The SpiNorFlash pack has no upstream and compiles into the library, so
    # there is nothing more to link. The bus under it is the board's.
    set(BDD_STORE_SOURCES
        BddTargetCmsisStore_NorFlash.c
        ${BDD_BOARD_NOR_FLASH_PROJECT_SOURCES}
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetNorFlashPart_Spi.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetNorFlashStore.c
    )
    set(BDD_STORE_LIBRARIES "")
else()
    solidsyslog_bdd_upstream(LITTLEFS_PATH SOLIDSYSLOG_LITTLEFS_PATH /opt/littlefs)
    # LittleFS upstream, under the upstream library's relaxations: lfs.c raises
    # well over a hundred diagnostics against this project's -Werror set, which
    # is not upstream's problem and not ours to pin a version over.
    set(BDD_STORE_UPSTREAM_SOURCES
        ${LITTLEFS_PATH}/lfs.c
        ${LITTLEFS_PATH}/lfs_util.c
    )
    set(BDD_STORE_UPSTREAM_INCLUDES ${LITTLEFS_PATH})    # lfs.h, lfs_util.h
    # The block device under LittleFS is the board's, over whichever medium it
    # has for it.
    set(BDD_STORE_SOURCES
        BddTargetCmsisStore_LittleFs.c
        ${BDD_BOARD_LITTLEFS_PROJECT_SOURCES}
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetLittleFsMount.c
    )
    set(BDD_STORE_LIBRARIES
        SolidSyslog::LittleFs                         # LittleFS file adapter (sources)
    )
endif()

# lwIP ships its source lists as *_SRCS variables via Filelists.cmake. For
# NO_SYS=0 we consume the IPv4 core set plus the api/ set, which already names
# every translation unit the sockets layer needs - sockets.c, api_lib.c,
# api_msg.c, netbuf.c and netdb.c alongside tcpip.c. They are compiled either
# way; LWIP_SOCKET in lwipopts.h is what makes them more than empty, at a cost
# of about 12 KB of text. The IPv6 core set joins them only in the dual-stack
# build below.
include(${LWIP_DIR}/src/Filelists.cmake)

# --- The address families ---------------------------------------------------
#
# One target, two reaches: IPv4 alone by default, and IPv4 with IPv6 where the
# configure sets SOLIDSYSLOG_BDD_ADDRESSING to DUAL_STACK (the
# cmsis-cross-lwip-dualstack preset). Each branch says which of our sources
# fill the addressing seam, which upstream it compiles beyond the IPv4 core,
# and what both the stack and our code are defined with - lwipopts.h reads
# BDD_TARGET_LWIP_IPV6, and the pack's dual-stack classes compile to nothing
# without the option it sets.
if(SOLIDSYSLOG_BDD_ADDRESSING STREQUAL "DUAL_STACK")
    set(BDD_ADDRESSING_SOURCES
        BddTargetCmsisAddressing_DualStack.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetLwipAddresses_DualStack.c)
    set(BDD_ADDRESSING_UPSTREAM_SOURCES ${lwipcore6_SRCS})
    set(BDD_ADDRESSING_DEFINITIONS BDD_TARGET_LWIP_IPV6=1)
else()
    set(BDD_ADDRESSING_SOURCES
        BddTargetCmsisAddressing_Ipv4.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetLwipAddresses_Ipv4.c)
    set(BDD_ADDRESSING_UPSTREAM_SOURCES "")
    set(BDD_ADDRESSING_DEFINITIONS "")
endif()

set(LWIP_CONTRIB_FREERTOS_DIR "${LWIP_DIR}/contrib/ports/freertos")


# --- Upstream OBJECT library --------------------------------------------------
#
# FreeRTOS kernel + lwIP IPv4 core + lwIP api (tcpip thread) + the contrib
# FreeRTOS sys_arch + the board's third-party Ethernet driver, compiled with the
# relaxed warning set those upstream / third-party sources require. The
# executable consumes the objects via $<TARGET_OBJECTS:...> so the relaxations
# don't leak into project code.

add_library(solid_syslog_cmsis_lwip_upstream OBJECT
    ${BDD_KERNEL_UPSTREAM_SOURCES}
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
    # The store's upstream, where it has one.
    ${BDD_STORE_UPSTREAM_SOURCES}
)

target_compile_options(solid_syslog_cmsis_lwip_upstream PRIVATE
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

target_compile_definitions(solid_syslog_cmsis_lwip_upstream PRIVATE
    ${BDD_BOARD_DEFINITIONS}
    ${BDD_ADDRESSING_DEFINITIONS}
)

target_include_directories(solid_syslog_cmsis_lwip_upstream PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}                       # lwipopts.h
    ${BDD_KERNEL_UPSTREAM_INCLUDES}                   # FreeRTOSConfig.h, kernel, CMSIS-RTOS2
    ${BDD_BOARD_INCLUDES}                             # the device facts FreeRTOSConfig.h reads
    ${BDD_BOARD_SYSTEM_INCLUDES}                      # the board vendor's headers
    ${LWIP_SHARED_DIR}                                 # arch/cc.h
    ${BDD_BOARD_LWIP_INCLUDES}                        # the controller driver's headers
    ${LWIP_DIR}/src/include
    ${LWIP_CONTRIB_FREERTOS_DIR}/include              # arch/sys_arch.h
    ${BDD_STORE_UPSTREAM_INCLUDES}
)

# --- The TLS pack ----------------------------------------------------------
#
# One target, two builds: Mbed TLS by default, wolfSSL where the configure
# names the WolfSsl pack (the cmsis-cross-lwip-wolfssl preset). Each branch
# says which upstream it compiles, which of our sources fill the TLS and
# at-rest seams, and what the executable links and defines.
if(SOLIDSYSLOG_WOLFSSL)
    solidsyslog_bdd_upstream(WOLFSSL_SOURCE_DIR SOLIDSYSLOG_WOLFSSL_SOURCE_DIR /opt/wolfssl-src PROBE wolfssl/ssl.h)

    # wolfSSL from source, the way an embedded integrator builds it: the file
    # list, compiled under this target's user_settings.h. Its own CMake is not
    # used - it probes for a hosted system this target is not. Every file
    # gates itself on the settings, so one the build has no use for compiles
    # to nothing.
    set(WOLFSSL_USER_SETTINGS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/wolfssl")
    add_library(solid_syslog_cmsis_wolfssl_upstream OBJECT
        ${WOLFSSL_SOURCE_DIR}/src/internal.c
        ${WOLFSSL_SOURCE_DIR}/src/keys.c
        ${WOLFSSL_SOURCE_DIR}/src/ssl.c
        ${WOLFSSL_SOURCE_DIR}/src/tls.c
        ${WOLFSSL_SOURCE_DIR}/src/tls13.c
        ${WOLFSSL_SOURCE_DIR}/src/wolfio.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/aes.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/asn.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/coding.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/dh.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/ecc.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/error.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/hash.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/hmac.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/kdf.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/logging.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/memory.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/random.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/rsa.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/sha.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/sha256.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/sha512.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/signature.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/sp_int.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/wc_encrypt.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/wc_port.c
        ${WOLFSSL_SOURCE_DIR}/wolfcrypt/src/wolfmath.c
    )
    target_compile_options(solid_syslog_cmsis_wolfssl_upstream PRIVATE
        ${BDD_BOARD_ARCH_FLAGS}
        -ffunction-sections
        -fdata-sections
        -fno-common
        -w
    )
    target_compile_definitions(solid_syslog_cmsis_wolfssl_upstream PRIVATE WOLFSSL_USER_SETTINGS)
    target_include_directories(solid_syslog_cmsis_wolfssl_upstream PRIVATE
        ${WOLFSSL_USER_SETTINGS_DIR}                  # user_settings.h
        ${WOLFSSL_SOURCE_DIR}
        ${BDD_KERNEL_UPSTREAM_INCLUDES}               # cmsis_os2.h, for wolfSSL's CMSIS-RTOS2 port
    )
    set_target_properties(solid_syslog_cmsis_wolfssl_upstream PROPERTIES
        C_CLANG_TIDY ""
        C_CPPCHECK ""
    )

    set(BDD_TLS_SOURCES
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetSecurityPolicy_WolfSsl.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTlsSender_WolfSsl_InnerStream.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetWolfSslBakedCredentials.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetWolfSslPort.c
        $<TARGET_OBJECTS:solid_syslog_cmsis_wolfssl_upstream>
    )
    set(BDD_TLS_LIBRARIES
        SolidSyslog::WolfSsl                          # TLS Stream + HMAC/AES-GCM policy adapters (sources)
    )
    # The pack's sources, and ours that include wolfSSL headers, must see the
    # settings the library was compiled under. The handshake runs on the service
    # thread and peaks near 22 KiB of stack under these settings, read from the
    # [stack-hwm] line the target prints on `quit`, so this build gives that
    # thread more than the pipeline's default.
    set(BDD_TLS_DEFINITIONS WOLFSSL_USER_SETTINGS BDD_TARGET_SERVICE_STACK_BYTES=32768U)
    set(BDD_TLS_INCLUDES ${WOLFSSL_USER_SETTINGS_DIR})
    # wolfSSL's headers are not clean under this project's warning set, which
    # upstream does not build with. SYSTEM silences them without relaxing
    # anything we compile.
    set(BDD_TLS_SYSTEM_INCLUDES ${WOLFSSL_SOURCE_DIR})
else()
    solidsyslog_bdd_upstream(MBEDTLS_SOURCE_DIR SOLIDSYSLOG_MBEDTLS_DIR /opt/mbedtls PROBE CMakeLists.txt)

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

    set(BDD_TLS_SOURCES
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetSecurityPolicy_MbedTls.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetMbedTlsCredentials.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTlsSender_MbedTls.c
    )
    set(BDD_TLS_LIBRARIES
        SolidSyslog::MbedTls                          # TLS Stream + HMAC/AES-GCM policy adapters (sources)
        mbedtls mbedx509 mbedcrypto                   # mbedTLS upstream (subproject, cross-compiled)
    )
    # Platform/MbedTls/Source/*.c include <mbedtls/ssl.h>; they MUST see the
    # same user config as the mbedTLS library itself, otherwise struct sizes
    # and the enabled-feature bitset diverge between the consumer and the
    # library.
    set(BDD_TLS_DEFINITIONS MBEDTLS_USER_CONFIG_FILE=${MBEDTLS_USER_CONFIG_HEADER})
    set(BDD_TLS_INCLUDES "")
    set(BDD_TLS_SYSTEM_INCLUDES "")
endif()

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

add_executable(SolidSyslogBddTargetCmsis
    main.c
    ${BDD_ADDRESSING_SOURCES}
    ${BDD_BOARD_PROJECT_SOURCES}
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/Syscalls.c
    ${BDD_BOARD_LWIP_PROJECT_SOURCES}
    # SolidSyslog platform adapters arrive via the SolidSyslog::* pack umbrellas
    # linked below: LwipSocket (Address/Datagram/TcpStream/
    # Resolver), CmsisRtos (Mutex + SysUpTime), the TLS pack (TLS Stream +
    # HMAC/AES-GCM policies), and the store's.
    ${BDD_STORE_SOURCES}
    # Counts what a store asks of a NOR flash, where the board has one.
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetCountingNorFlash.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetErrorText.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetRtosPipeline.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetKey.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetMessageSettings.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetOsPrimitives_CmsisRtos.c
    ${BDD_KERNEL_PROJECT_SOURCES}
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
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTlsConfig.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTlsInnerStream_LwipSocketTcp.c
    ${BDD_TLS_SOURCES}
    ${BAKED_PEM_HEADERS}
    $<TARGET_OBJECTS:solid_syslog_cmsis_lwip_upstream>
)

set_target_properties(SolidSyslogBddTargetCmsis PROPERTIES SUFFIX ".elf")

target_compile_options(SolidSyslogBddTargetCmsis PRIVATE
    ${BDD_BOARD_ARCH_FLAGS}
    -ffunction-sections
    -fdata-sections
    -fno-common
)

target_include_directories(SolidSyslogBddTargetCmsis PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}                       # lwipopts.h
    ${BDD_KERNEL_UPSTREAM_INCLUDES}                   # FreeRTOSConfig.h, kernel, CMSIS-RTOS2
    ${LWIP_SHARED_DIR}                                 # arch/cc.h
    ${BDD_BOARD_LWIP_INCLUDES}                        # the controller driver's headers
    ${BDD_BOARD_INCLUDES}                             # the device facts FreeRTOSConfig.h reads
    ${CMAKE_SOURCE_DIR}/Core/Interface                # SolidSyslog*.h
    ${CMAKE_SOURCE_DIR}/Core/Source                   # internal headers consumed by adapters
    # Platform/{LwipSocket,CmsisRtos}/{Interface,Source} and the TLS and store packs' include dirs
    # arrive transitively from the SolidSyslog::* pack umbrellas linked below.
    ${BAKED_PEMS_DIR}                                 # BddBaked*.h (xxd -i output)
    ${BDD_TLS_INCLUDES}
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common            # BddTargetInteractive.h, BddTargetSwitchConfig.h...
    ${LWIP_DIR}/src/include
    ${LWIP_CONTRIB_FREERTOS_DIR}/include              # arch/sys_arch.h (via lwip/sys.h)
)

# LittleFS's own lfs_util.h does not compile under -Wsign-conversion, which this
# project sets and upstream does not build with. SYSTEM silences its warnings
# without relaxing anything we compile - the same treatment
# docs/platforms/littlefs/setup.md tells an integrator on this bar to apply.
target_include_directories(SolidSyslogBddTargetCmsis SYSTEM PRIVATE
    ${BDD_STORE_UPSTREAM_INCLUDES}
    ${BDD_TLS_SYSTEM_INCLUDES}
    ${BDD_BOARD_SYSTEM_INCLUDES}                      # the board vendor's headers
)

target_link_libraries(SolidSyslogBddTargetCmsis PRIVATE
    ${PROJECT_NAME}                                   # libSolidSyslog.a (cross-compiled)
    SolidSyslog::LwipSocket                           # lwIP Sockets adapters (need LWIP_SOCKET/LWIP_NETCONN/LWIP_DNS=1)
    SolidSyslog::CmsisRtos                            # Mutex + SysUpTime adapters (sources)
    ${BDD_STORE_LIBRARIES}
    ${BDD_TLS_LIBRARIES}
)

# The wall clock this target hands its TLS library is seeded at configure time: the
# board has no RTC and no libc time() behind a syscall, and certificate
# validity only asks which side of a window the device is on. It drifts forward
# from the configure instant, which the ten-year test material absorbs.
string(TIMESTAMP SOLIDSYSLOG_BDD_BUILD_EPOCH "%s" UTC)

target_compile_definitions(SolidSyslogBddTargetCmsis PRIVATE
    ${BDD_BOARD_DEFINITIONS}
    ${BDD_ADDRESSING_DEFINITIONS}
    ${BDD_TLS_DEFINITIONS}
    BDD_TARGET_BUILD_EPOCH=${SOLIDSYSLOG_BDD_BUILD_EPOCH}
)

# -Werror stops at the compiler, so the linker's warnings are made fatal here.
# The one nosys.specs raises says a libc call refers to a stub that always
# fails. The linker raises it on the reference, before --gc-sections has run,
# so it can name code that is not in the image.
target_link_options(SolidSyslogBddTargetCmsis PRIVATE
    ${BDD_BOARD_ARCH_FLAGS}
    -T${BDD_BOARD_LINKER_SCRIPT}
    --specs=nano.specs
    --specs=nosys.specs
    -Wl,--fatal-warnings
    -Wl,--gc-sections
    -Wl,-Map=$<TARGET_FILE:SolidSyslogBddTargetCmsis>.map
)

set_target_properties(SolidSyslogBddTargetCmsis PROPERTIES
    LINK_DEPENDS ${BDD_BOARD_LINKER_SCRIPT})
