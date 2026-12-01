include(${CMAKE_CURRENT_LIST_DIR}/Sources.cmake)

add_library(${PROJECT_NAME} STATIC ${SOLIDSYSLOG_CORE_SOURCES})

target_include_directories(${PROJECT_NAME}
    PUBLIC  ${SolidSyslog_SOURCE_DIR}/Core/Interface
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(${PROJECT_NAME} PUBLIC SolidSyslogTunables)

if(SOLIDSYSLOG_POSIX)
    target_link_libraries(${PROJECT_NAME} PUBLIC rt)
endif()

# Top-level only — see solidsyslog_install_public_headers() in the root
# CMakeLists for why a nested build installs nothing.
if(SOLIDSYSLOG_IS_TOP_LEVEL)
    include(GNUInstallDirs)

    install(TARGETS ${PROJECT_NAME}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )

    install(DIRECTORY ${SolidSyslog_SOURCE_DIR}/Core/Interface/
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
        FILES_MATCHING PATTERN "*.h"
    )
endif()
