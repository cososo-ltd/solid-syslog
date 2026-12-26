# Zephyr BDD target, Kconfig-wired logger

A second BDD target for Zephyr, which wires nothing. Its `prj.conf` turns on
`CONFIG_SOLIDSYSLOG_LOGGER`, and the Zephyr pack creates the logger, its
UDP and TCP senders, its structured data, its service thread and, in two of its
builds, its store before `main()` runs. It is how that logger is accepted: the
[Zephyr BDD target](../Zephyr/README.md) wires its own pipeline by hand and
covers everything else the pack fills.

It is built without user mode, so the logger's channel is not part of it.

| File | What it is |
|---|---|
| `CMakeLists.txt` | Names this repository as a Zephyr module and adds `main.c`, the console the BDD targets share and the Zephyr target's board seam |
| `prj.conf` | The wiring: the logger's transports, ports, APP-NAME and structured data, beside the parts of Zephyr it needs |
| `VERSION` | The application's version, which the logger sends as the origin element's `swVersion`. No line of `prj.conf` states it |
| `boards/mps2_an385.conf` | The settings for QEMU's `mps2-an385` machine |
| `boards/native_sim_native_64.conf`, `boards/native_sim_native_64.overlay` | The settings for Zephyr's `native_sim` board: its offloaded sockets, its console on the program's standard input and output, and the partitions of its simulated flash that hold the store and its key |
| `store-flash-native-sim.conf` | With `store-flash.conf` on `native_sim`: lets the simulated flash program a byte twice, as the store needs |
| `boards/nucleo_f767zi.overlay` | ST's NUCLEO-F767ZI, as the [Zephyr BDD target](../Zephyr/README.md) describes it |
| `store-flash-nucleo-f767zi.conf`, `store-flash-nucleo-f767zi.overlay`, `tls-nucleo-f767zi.conf` | With `store-flash.conf` and `tls.conf` on the NUCLEO-F767ZI, the last in place of `store-flash.overlay`: the store and its key on partitions of the board's W25Q128 flash, and the name the collector's certificate carries, since the board addresses the collector by its address |
| `main.c` | The harness's console, and two of the functions the pack asks the application for: whether it captures, which `set capture` changes, and the timeQuality. `transport tls` and `transport mtls` both select the one TLS sender, which Kconfig made mutual or not |
| `BddTargetLoggerStructuredData.c` | The one element the application adds to every record, `[location@32473 site="Test bench"]`, which the logger asks for as it is created |
| `BddTargetLoggerCollector.c` | The collector the application answers the logger with, which `set host`, `set port`, `set transport`, `set tls-port` and `set tls-name` change. `set collector HOST:PORT` moves the host and the port in one change |
| `store-files.conf`, `store-files.overlay` | A second build: the store in files on LittleFS over the target's disk, sealed with HMAC-SHA256 |
| `store-flash.conf`, `store-flash.overlay` | A third build: the store directly on a flash partition, sealed with AES-256-GCM |
| `tls.conf`, `mtls.conf` | TLS as a third transport, added to the second build, and mutual TLS, added to the third with `tls.conf` |
| `BddTargetLoggerTls*.c` | What a TLS logger needs of the application: the test credentials, registered under the security tags Kconfig names, and the collector's TLS port and the name on its certificate, which the harness sets |
| `BddTargetLoggerVolume_*.c` | What a store in files needs of the application: the volume, mounted before the application answers that the store is ready. Under QEMU it is a disk the host holds, and on `native_sim` a partition of the simulated flash |
| `BddTargetLoggerMedia_*.c` | `set store wipe` on a board: erases what the store wrote to its flash partition and the whole of its key's, which a board keeps through the reset that starts each scenario |
| `BddTargetLoggerKey*.c` | What a sealed store needs of the application: a persistent PSA key under the id Kconfig names, kept in Zephyr's secure storage on a partition of the flash, and the function the pack asks whether the store is ready. `set key` destroys the key and imports it again |

The `build-zephyr` CI lane builds all three and `bdd-zephyr-logger-syslogng`
runs them under QEMU: the first through the scenarios tagged `@kconfig_logger`,
and each build with a store through those tagged `@kconfig_logger_store` for
its policy and `@kconfig_logger_tls` for its kind of TLS. The services for the two are `behave-zephyr-logger-files` and
`behave-zephyr-logger-flash`.
[`docs/builds.md`](../../../docs/builds.md#zephyr---west-build) has the build
command. To run the pair after building:

```bash
docker compose -f ci/docker-compose.bdd.yml \
    up --abort-on-container-exit --exit-code-from behave-zephyr-logger \
    behave-zephyr-logger syslog-ng-zephyr
```

## On native_sim

The same three builds are made for `native_sim/native/64`, where the
application is a program of the machine it is built on. The harness starts it
as a process and drives it as it drives an image under QEMU. It runs in the
Behave container, which shares the collector's network, so its sockets are the
container's own. Its simulated flash is the file `flash.bin` in the directory
Behave runs from, which the harness removes around each scenario.

`bdd-zephyr-native-sim-syslogng` runs them through the same scenarios, with
the services `behave-zephyr-native-sim`, `behave-zephyr-native-sim-files` and
`behave-zephyr-native-sim-flash`:

```bash
docker compose -f ci/docker-compose.bdd.yml \
    up --abort-on-container-exit --exit-code-from behave-zephyr-native-sim \
    behave-zephyr-native-sim syslog-ng-zephyr
```

## On the NUCLEO-F767ZI

Two of the builds are made for ST's NUCLEO-F767ZI, with the board's
addresses, as the [Zephyr BDD target](../Zephyr/README.md) is: the first, with
no store, and the third with `tls.conf` and `mtls.conf`, its store and its key
on partitions of the board's W25Q128 flash. The board shows a banner naming the
image, `ZEPHYR_LOGGER` or `ZEPHYR_LOGGER_FLASH`, and the commit, and keeps the
time in its real-time clock.
[`Run-NucleoF767ziBdd.ps1`](../Boards/NucleoF767zi/README.md#running-the-bdd-scenarios)
builds each, writes it to the board and runs the scenarios its build runs under
QEMU, as `-Target zephyr-logger` and `-Target zephyr-logger-flash`, less those
that name the collector by a name: the board has no DNS server.
[`docs/builds.md`](../../../docs/builds.md#zephyr---west-build) has the build
commands. `build-nucleo-zephyr` builds both with no addresses.
