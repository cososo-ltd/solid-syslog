# SolidSyslog as a Zephyr module. Zephyr's build reads this file once Kconfig
# has run, and the repository's root CMakeLists.txt has no part in it.
if(CONFIG_SOLIDSYSLOG)
    include(${ZEPHYR_CURRENT_MODULE_DIR}/Core/Source/Sources.cmake)
    list(TRANSFORM SOLIDSYSLOG_CORE_SOURCES PREPEND ${ZEPHYR_CURRENT_MODULE_DIR}/Core/Source/)

    # The classes of the Zephyr pack that Kconfig selects. The logger's symbol
    # is the one an application writes, and does not carry the pack's name.
    include(${ZEPHYR_CURRENT_MODULE_DIR}/Platform/Zephyr/Source/Sources.cmake)
    set(solidsyslog_pack_sources "")
    foreach(class IN LISTS SOLIDSYSLOG_ZEPHYR_CLASSES)
        set(solidsyslog_class_symbol CONFIG_SOLIDSYSLOG_ZEPHYR_${class})
        if(class STREQUAL "LOGGER")
            set(solidsyslog_class_symbol CONFIG_SOLIDSYSLOG_LOGGER)
        endif()
        if(${solidsyslog_class_symbol})
            foreach(source IN LISTS SOLIDSYSLOG_ZEPHYR_${class}_SOURCES)
                list(APPEND solidsyslog_pack_sources ${ZEPHYR_CURRENT_MODULE_DIR}/Platform/Zephyr/Source/${source})
            endforeach()
        endif()
    endforeach()

    if((CONFIG_SOLIDSYSLOG_LOGGER_STORE_POLICY_HMAC_SHA256 OR CONFIG_SOLIDSYSLOG_LOGGER_STORE_POLICY_AES_GCM)
            AND NOT DEFINED CONFIG_SOLIDSYSLOG_LOGGER_STORE_KEY_ID)
        message(FATAL_ERROR "The logger's store has a keyed policy and no key: "
            "set SOLIDSYSLOG_LOGGER_STORE_KEY_ID")
    endif()
    if(CONFIG_SOLIDSYSLOG_LOGGER_TLS AND NOT DEFINED CONFIG_SOLIDSYSLOG_LOGGER_TLS_TRUST_TAG)
        message(FATAL_ERROR "The logger sends over TLS and has no trust anchors: "
            "set SOLIDSYSLOG_LOGGER_TLS_TRUST_TAG")
    endif()
    if(CONFIG_SOLIDSYSLOG_LOGGER AND NOT CONFIG_SOLIDSYSLOG_LOGGER_UDP
            AND NOT CONFIG_SOLIDSYSLOG_LOGGER_TCP AND NOT CONFIG_SOLIDSYSLOG_LOGGER_TLS)
        message(FATAL_ERROR "SOLIDSYSLOG_LOGGER has no transport: "
            "set SOLIDSYSLOG_LOGGER_UDP, SOLIDSYSLOG_LOGGER_TCP or SOLIDSYSLOG_LOGGER_TLS")
    endif()

    # The tunables Kconfig carries, written as the header the library reads
    # its overrides from. A negative value is written without the suffix, so
    # that the library's own floor check sees it as negative and refuses it.
    file(STRINGS ${ZEPHYR_CURRENT_MODULE_DIR}/Core/Interface/SolidSyslogTunablesDefaults.h solidsyslog_tunable_names
        REGEX "^#define SOLIDSYSLOG_[A-Z0-9_]+ [0-9]+U$")
    list(TRANSFORM solidsyslog_tunable_names REPLACE "^#define (SOLIDSYSLOG_[A-Z0-9_]+) .*$" "\\1")
    set(solidsyslog_tunables "/* Generated from Kconfig by the SolidSyslog Zephyr module. */\n")
    foreach(name IN LISTS solidsyslog_tunable_names)
        if(DEFINED CONFIG_${name})
            string(REGEX REPLACE "^([0-9]+)$" "\\1U" value "${CONFIG_${name}}")
            string(APPEND solidsyslog_tunables "#define ${name} ${value}\n")
        endif()
    endforeach()
    set(solidsyslog_tunables_file ${CMAKE_CURRENT_BINARY_DIR}/SolidSyslogZephyrTunables.h)
    file(CONFIGURE OUTPUT ${solidsyslog_tunables_file} CONTENT "${solidsyslog_tunables}" @ONLY)

    # Every file in the build takes both, the application's included: a public
    # header sizes the application's own storage from a tunable.
    zephyr_include_directories(
        ${ZEPHYR_CURRENT_MODULE_DIR}/Core/Interface
        ${ZEPHYR_CURRENT_MODULE_DIR}/Platform/Zephyr/Interface
    )
    zephyr_compile_definitions(SOLIDSYSLOG_USER_TUNABLES_FILE="${solidsyslog_tunables_file}")

    # The pack's sources reach Core's pool allocator, which is not public.
    zephyr_library_named(solidsyslog)
    zephyr_library_sources(${SOLIDSYSLOG_CORE_SOURCES} ${solidsyslog_pack_sources})
    zephyr_library_include_directories(${ZEPHYR_CURRENT_MODULE_DIR}/Core/Source)

    # The clock breaks a time down with gmtime_r, which a C library that keeps
    # to the language standard declares only when asked for POSIX.
    set_source_files_properties(${ZEPHYR_CURRENT_MODULE_DIR}/Platform/Zephyr/Source/SolidSyslogZephyrClock.c
        PROPERTIES COMPILE_DEFINITIONS _POSIX_C_SOURCE=200809L)

    # The channel's system call is declared in a header of the pack's own.
    zephyr_syscall_include_directories(${ZEPHYR_CURRENT_MODULE_DIR}/Platform/Zephyr/Source)

    # Zephyr 4.5 gave a flash driver the means to say whether its erased bytes
    # read back, and the NOR flash asks where it can.
    if(NOT KERNEL_VERSION_STRING VERSION_LESS 4.5)
        zephyr_library_compile_definitions(SOLIDSYSLOG_ZEPHYR_FLASH_REPORTS_READBACK)
    endif()
endif()
