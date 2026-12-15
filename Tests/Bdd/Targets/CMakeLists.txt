# Platform-agnostic tests always included.
set(BDD_TARGET_TEST_SOURCES
    BddTargetAppNameTest.cpp
    BddTargetCalendarTest.cpp
    BddTargetClockTest.cpp
    BddTargetCountingNorFlashTest.cpp
    BddTargetCustomSdTest.cpp
    BddTargetErrorTextTest.cpp
    BddTargetIpsTest.cpp
    BddTargetKeyTest.cpp
    BddTargetLanguageTest.cpp
    BddTargetLineAssemblerTest.cpp
    BddTargetMessageSettingsTest.cpp
    BddTargetSdCardTest.cpp
    BddTargetStoreReadyTest.cpp
    Boards/NucleoF767zi/Bringup/BddTargetSpiNorFlashTest.cpp
    BddTargetStoreSettingsTest.cpp
    BddTargetTickedClockTest.cpp
    BddTargetTlsConfigTest.cpp
    FakeSdCard.cpp
    Boards/NucleoF767zi/Bringup/FakeSpiNorFlash.cpp
    main.cpp
)

set(BDD_TARGET_PRODUCTION_SOURCES
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetAppName.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetCalendar.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetClock.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetCountingNorFlash.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetCustomSd.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetErrorText.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetIps.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetKey.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetLanguage.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetLineAssembler.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetStoreReady.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetMessageSettings.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetSdCard.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Boards/NucleoF767zi/Bringup/BddTargetSpiNorFlash.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetStoreSettings.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTickedClock.c
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetTlsConfig.c
)

set(BDD_TARGET_TEST_INCLUDE_DIRS
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common
    ${CMAKE_SOURCE_DIR}/Bdd/Targets/Boards/NucleoF767zi/Bringup     # the bring-up image's flash driver
    ${CMAKE_CURRENT_SOURCE_DIR}/Boards/NucleoF767zi/Bringup         # FakeSpiNorFlash.h
    ${CMAKE_SOURCE_DIR}/Core/Source
)

if(SOLIDSYSLOG_POSIX)
    list(APPEND BDD_TARGET_TEST_SOURCES
        BddTargetBlockFilesTest.cpp
        BddTargetCommandLineTest.cpp
        BddTargetInteractiveTest.cpp
        BddTargetServiceThreadTest.cpp
        BddTargetSharedTlsSlotTest.cpp
        BddTargetStderrErrorHandlerTest.cpp
        BddTargetSwitchConfigTest.cpp
    )
    list(APPEND BDD_TARGET_PRODUCTION_SOURCES
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetBlockFiles.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Linux/BddTargetCommandLine.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetServiceThread.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetSharedTlsSlot.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetStderrErrorHandler.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Linux/BddTargetTcpConfig.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Linux/BddTargetUdpConfig.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetInteractive.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetSwitchConfig.c
    )
    list(APPEND BDD_TARGET_TEST_INCLUDE_DIRS
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Linux
    )
endif()

if(SOLIDSYSLOG_WINSOCK AND HAVE_WINDOWS_PLATFORM)
    list(APPEND BDD_TARGET_TEST_SOURCES
        BddTargetWindowsCommandLineTest.cpp
    )
    list(APPEND BDD_TARGET_PRODUCTION_SOURCES
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Windows/BddTargetWindowsCommandLine.c
    )
    list(APPEND BDD_TARGET_TEST_INCLUDE_DIRS
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Windows
    )
endif()

# The store a target keeps directly on a NOR flash runs over the SpiNorFlash
# pack, and the part the QEMU machine simulates sits behind that pack's bus, so
# their tests build where the pack does.
if(SOLIDSYSLOG_SPINORFLASH)
    list(APPEND BDD_TARGET_TEST_SOURCES
        BddTargetNorFlashStoreTest.cpp
        Boards/Mps2An385/SimulatedSpiNorFlashTest.cpp
    )
    list(APPEND BDD_TARGET_PRODUCTION_SOURCES
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetNorFlashPart_Spi.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Common/BddTargetNorFlashStore.c
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Boards/Mps2An385/SimulatedSpiNorFlash.c
    )
    list(APPEND BDD_TARGET_TEST_INCLUDE_DIRS
        ${CMAKE_SOURCE_DIR}/Bdd/Targets/Boards/Mps2An385            # the QEMU machine's simulated flash part
    )
endif()

add_executable(BddTargetTests ${BDD_TARGET_TEST_SOURCES})

target_link_libraries(BddTargetTests PRIVATE ${PROJECT_NAME} NorFlashFake CppUTest CppUTestExt Threads::Threads)

if(SOLIDSYSLOG_SPINORFLASH)
    target_link_libraries(BddTargetTests PRIVATE SpiNorFlashPartFake ErrorHandlerFake)
endif()

if(SOLIDSYSLOG_POSIX)
    target_link_libraries(BddTargetTests PRIVATE PosixFakes)
endif()

target_include_directories(BddTargetTests PRIVATE ${BDD_TARGET_TEST_INCLUDE_DIRS})

target_sources(BddTargetTests PRIVATE ${BDD_TARGET_PRODUCTION_SOURCES})

solidsyslog_add_test(BddTargetTests)
