# Zephyr BDD target, Kconfig-wired logger

A second BDD target for Zephyr, which wires nothing. Its `prj.conf` turns on
`CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER`, and the Zephyr pack creates the logger, its
UDP and TCP senders, its structured data, its service thread and, in two of its
builds, its store before `main()` runs. It is how that logger is accepted: the
[Zephyr BDD target](../Zephyr/README.md) wires its own pipeline by hand and
covers everything else the pack fills.

It is built without user mode, so the logger's channel is not part of it.

| File | What it is |
|---|---|
| `CMakeLists.txt` | Names this repository as a Zephyr module and adds `main.c`, the console the BDD targets share and the Zephyr target's board seam |
| `prj.conf` | The wiring: the logger's transports, ports, APP-NAME and structured data, beside the parts of Zephyr it needs |
| `boards/mps2_an385.conf` | The settings for QEMU's `mps2-an385` machine |
| `main.c` | The harness's console. A `set` that changes the logger while it runs goes to `SolidSyslogZephyrLogger.h`: `host`, `transport` and `capture`. `transport tls` and `transport mtls` both select the one TLS sender, which Kconfig made mutual or not. It also defines the timeQuality function the pack asks the application for |
| `store-files.conf`, `store-files.overlay` | A second build: the store in files on LittleFS over the target's disk, sealed with HMAC-SHA256 |
| `store-flash.conf`, `store-flash.overlay` | A third build: the store directly on a flash partition, sealed with AES-256-GCM |
| `tls.conf`, `mtls.conf` | TLS as a third transport, added to the second build, and mutual TLS, added to the third with `tls.conf` |
| `BddTargetLoggerTls*.c` | What a TLS logger needs of the application: the test credentials, registered under the security tags Kconfig names before the collector is named |
| `BddTargetLoggerVolume_*.c` | What a store in files needs of the application: the volume, mounted before the store is said to be ready |
| `BddTargetLoggerKey*.c` | What a sealed store needs of the application: a persistent PSA key under the id Kconfig names, kept in Zephyr's secure storage on a partition of the flash, and the call that says the store is ready. `set key` destroys the key and imports it again |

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
