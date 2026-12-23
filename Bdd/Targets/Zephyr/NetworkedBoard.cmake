# What a Zephyr BDD application needs on a board cabled to a real network,
# shared by the applications in Bdd/Targets/Zephyr and Bdd/Targets/ZephyrLogger.
# Included before find_package(Zephyr), because it adds a configuration
# fragment.
#
# The collector is addressed by name where the board has a DNS server to ask.
set(bdd_collector_host "syslog-ng")

# A board on a real network takes a static address, which depends on the
# network it is cabled to. Each address is a cache variable, as it is for the
# board's other images, and reaches Zephyr as a configuration fragment written
# into the build tree, so that no address is ever committed. The defaults are
# from 192.0.2.0/24, the block RFC 5737 reserves for documentation, so an image
# built without them - CI's - reaches nothing. With no DNS server the collector
# is addressed by its address.
if(BOARD MATCHES "^nucleo_f767zi")
    set(SOLIDSYSLOG_BDD_BOARD_IP "192.0.2.2" CACHE STRING "The board's own IPv4 address")
    set(SOLIDSYSLOG_BDD_BOARD_NETMASK "255.255.255.0" CACHE STRING "The board's IPv4 netmask")
    set(SOLIDSYSLOG_BDD_BOARD_GATEWAY "192.0.2.1" CACHE STRING "The board's IPv4 gateway")
    set(SOLIDSYSLOG_BDD_BOARD_ORACLE "192.0.2.1" CACHE STRING
        "The IPv4 address the board reaches the syslog collector at")
    set(bdd_board_addresses ${CMAKE_CURRENT_BINARY_DIR}/bdd-board-addresses.conf)
    file(WRITE ${bdd_board_addresses}
        "CONFIG_NET_CONFIG_MY_IPV4_ADDR=\"${SOLIDSYSLOG_BDD_BOARD_IP}\"\n"
        "CONFIG_NET_CONFIG_MY_IPV4_NETMASK=\"${SOLIDSYSLOG_BDD_BOARD_NETMASK}\"\n"
        "CONFIG_NET_CONFIG_MY_IPV4_GW=\"${SOLIDSYSLOG_BDD_BOARD_GATEWAY}\"\n")
    list(APPEND EXTRA_CONF_FILE
        ${CMAKE_CURRENT_LIST_DIR}/boards/nucleo_f767zi-network.conf
        ${bdd_board_addresses})
    set(bdd_collector_host "${SOLIDSYSLOG_BDD_BOARD_ORACLE}")
    # The name in the banner, which the board's runner reads.
    set(bdd_board_name "NUCLEO-F767ZI")
endif()

# The banner a board with no emulator shows when it starts, naming the board,
# the image and the commit the image was built from, which the board's runner
# checks before it runs anything. Only the file that prints the banner reads
# the commit, so only it is rebuilt when the commit changes.
function(bdd_zephyr_board_banner image)
    include(${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../Boards/BuildCommit.cmake)
    bdd_board_build_commit(build_commit "${CMAKE_CURRENT_SOURCE_DIR}")
    set_source_files_properties(${CMAKE_CURRENT_FUNCTION_LIST_DIR}/BddTargetBoardRun_Console.c
        PROPERTIES COMPILE_DEFINITIONS
        "BDD_TARGET_BOARD_NAME=\"${bdd_board_name}\";BDD_TARGET_BOARD_IMAGE=\"${image}\";BDD_TARGET_BOARD_BUILD_COMMIT=\"${build_commit}\"")
endfunction()
