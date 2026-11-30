# Zephyr BDD target

The BDD target for Zephyr. At present it is a bring-up application: a banner,
one message logged to the Null sender, each line received echoed back, and the
line `send` also sends one RFC 5424 message to the collector over UDP, which
the library has no part in. It proves what the stories after it stand on:
Zephyr builds for the board in the image CI uses, the library builds and links
as a Zephyr module with its tunables set from Kconfig, the console works in
both directions, and a datagram from Zephyr's own network stack reaches the
collector under QEMU's user-mode networking.

The `build-zephyr` CI lane builds it and `bdd-zephyr-syslogng` runs it under
QEMU against its own syslog-ng oracle. [`docs/builds.md`](../../../docs/builds.md#zephyr---west-build)
has the build commands.

## A Zephyr application

Unlike the other targets under `Bdd/Targets/`, this one is not reached from
the repository's root `CMakeLists.txt`. It is a Zephyr application: Zephyr's
build system configures it, and supplies the toolchain, the kernel, the
network stack and the board. Nothing here names a compiler flag for the core,
a linker script or a driver source.

| File | What it is |
|---|---|
| `CMakeLists.txt` | Names this repository as a Zephyr module, finds Zephyr through `ZEPHYR_BASE` and adds this application's sources to the `app` target Zephyr defines |
| `prj.conf` | The Kconfig settings for every board: which parts of Zephyr are built in, such as networking and sockets, and the library with the tunables set for it |
| `boards/mps2_an385.conf` | The settings for one board, merged over `prj.conf` when that board is built. Zephyr finds the file by the board's name |
| `main.c` | The application |
| `bringup_check.py` | What the CI lane runs: the application under QEMU, checked at its console and at the collector |

The board is named when building, with `west build -b mps2/an385`, and what
hardware it has comes from the devicetree Zephyr ships for it. The console's
UART and the Ethernet controller are found there and not in this directory.

The library reaches the application as a Zephyr module. `CMakeLists.txt` adds
the repository's root to `EXTRA_ZEPHYR_MODULES`, Zephyr reads
`zephyr/module.yml` there, and `CONFIG_SOLIDSYSLOG=y` in `prj.conf` builds Core
and puts its headers on the include path.
[Adding it to your build](../../../docs/build-integration.md#zephyr) describes
the module.

Zephyr itself is not in this repository. The `zephyr` image carries a west
workspace at one pinned release, and
[its repository](https://github.com/cososo-ltd/ZephyrDocker) says how to make
the same workspace outside a container.

## Under QEMU

The board is QEMU's `mps2-an385` machine, the one the other cross targets run
on, and the harness launches it with the same arguments, from
`Bdd/features/steps/target_driver.py`.

- The network is the machine's emulated LAN9118 on QEMU's user-mode network,
  which `CONFIG_NET_QEMU_USER` selects. The target has the address QEMU gives
  a guest, and reaches the collector at the gateway address, where QEMU
  delivers what a guest sends to its host.
- The machine has no entropy device, and Zephyr's network stack draws its port
  numbers from one, so the board's settings enable Zephyr's test generator.
  Zephyr warns at every build that it is not secure, which is true and is
  accepted for an emulated board.
- The console is polled a byte at a time, as the other QEMU targets' are.

## Running it

```bash
docker compose -f ci/docker-compose.bdd.yml \
  up --abort-on-container-exit --exit-code-from behave-zephyr \
  behave-zephyr syslog-ng-zephyr
```

The run prints what the target showed at its console and ends with one line
saying whether the banner, the logger, the tunable, the echo and the message
at the collector all passed.
