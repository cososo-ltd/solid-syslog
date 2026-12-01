# ZephyrFakes - a host-side stand-in for the part of Zephyr's API that the
# adapters under Platform/Zephyr/ call, its headers included, so the suite
# builds wherever the compiler does.
#
# The stand-in carries only what the adapters call, so it can drift from the
# real API. The Zephyr build of the BDD target closes that: there the same
# sources compile against the headers Zephyr ships.
#
# Sources are listed by the test executables that need them; CMake only
# requires this file to exist.
