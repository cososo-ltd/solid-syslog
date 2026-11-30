# SolidSyslog as a Zephyr module. Zephyr's build reads this file once Kconfig
# has run, and the repository's root CMakeLists.txt has no part in it.
if(CONFIG_SOLIDSYSLOG)
    include(${ZEPHYR_CURRENT_MODULE_DIR}/Core/Source/Sources.cmake)
    list(TRANSFORM SOLIDSYSLOG_CORE_SOURCES PREPEND ${ZEPHYR_CURRENT_MODULE_DIR}/Core/Source/)

    zephyr_include_directories(${ZEPHYR_CURRENT_MODULE_DIR}/Core/Interface)

    zephyr_library_named(solidsyslog)
    zephyr_library_sources(${SOLIDSYSLOG_CORE_SOURCES})
endif()
