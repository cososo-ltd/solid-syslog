# Tests/Zephyr - host-side unit tests for the Zephyr adapters under
# Platform/Zephyr/Source/. Each test executable recompiles the adapter source
# under test against Tests/Support/ZephyrFakes and links against the fakes.
#
# There is no upstream guard: the fakes supply Zephyr's headers themselves, so
# there is no tree to be missing.

add_executable(SolidSyslogZephyrSysUpTimeTest
    SolidSyslogZephyrSysUpTimeTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Platform/Zephyr/Source/SolidSyslogZephyrSysUpTime.c
    ${CMAKE_SOURCE_DIR}/Tests/Support/ZephyrFakes/Source/ZephyrKernelFake.c
)

target_link_libraries(SolidSyslogZephyrSysUpTimeTest PRIVATE
    ${PROJECT_NAME}
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogZephyrSysUpTimeTest PRIVATE
    ${CMAKE_SOURCE_DIR}/Platform/Zephyr/Interface
    ${CMAKE_SOURCE_DIR}/Core/Interface
    ${CMAKE_SOURCE_DIR}/Tests/Support/ZephyrFakes/Interface
)

solidsyslog_add_test(SolidSyslogZephyrSysUpTimeTest)

add_executable(SolidSyslogZephyrMutexTest
    SolidSyslogZephyrMutexTest.cpp
    main.cpp
    ${CMAKE_SOURCE_DIR}/Platform/Zephyr/Source/SolidSyslogZephyrMutex.c
    ${CMAKE_SOURCE_DIR}/Platform/Zephyr/Source/SolidSyslogZephyrMutexStatic.c
    ${CMAKE_SOURCE_DIR}/Tests/Support/ZephyrFakes/Source/ZephyrMutexFake.c
)

target_link_libraries(SolidSyslogZephyrMutexTest PRIVATE
    ${PROJECT_NAME}
    ConfigLockFake
    ErrorHandlerFake
    CppUTest
    CppUTestExt
)

target_include_directories(SolidSyslogZephyrMutexTest PRIVATE
    ${CMAKE_SOURCE_DIR}/Platform/Zephyr/Interface
    ${CMAKE_SOURCE_DIR}/Core/Interface
    ${CMAKE_SOURCE_DIR}/Core/Source
    ${CMAKE_SOURCE_DIR}/Tests/Support
    ${CMAKE_SOURCE_DIR}/Tests/Support/ZephyrFakes/Interface
)

solidsyslog_add_test(SolidSyslogZephyrMutexTest)
