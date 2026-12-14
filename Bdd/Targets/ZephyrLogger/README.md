# Zephyr BDD target, Kconfig-wired logger

A second BDD target for Zephyr, which wires nothing. Its `prj.conf` turns on
`CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER`, and the Zephyr pack creates the logger, its
UDP and TCP senders, its structured data and its service thread before `main()`
runs. It is how that logger is accepted: the
[Zephyr BDD target](../Zephyr/README.md) wires its own pipeline by hand and
covers everything else the pack fills.

It is built without user mode, so the logger's channel is not part of it.

| File | What it is |
|---|---|
| `CMakeLists.txt` | Names this repository as a Zephyr module and adds `main.c`, the console the BDD targets share and the Zephyr target's board seam |
| `prj.conf` | The wiring: the logger's transports, ports, collector, APP-NAME and structured data, beside the parts of Zephyr it needs |
| `boards/mps2_an385.conf` | The settings for QEMU's `mps2-an385` machine |
| `main.c` | The harness's console. A `set` that changes the logger while it runs goes to `SolidSyslogZephyrLogger.h`: `host`, `transport` and `capture`. It also defines the timeQuality function the pack asks the application for |

The `build-zephyr` CI lane builds it and `bdd-zephyr-logger-syslogng` runs it
under QEMU, through the scenarios tagged `@kconfig_logger`.
[`docs/builds.md`](../../../docs/builds.md#zephyr---west-build) has the build
command. To run the pair after building:

```bash
docker compose -f ci/docker-compose.bdd.yml \
    up --abort-on-container-exit --exit-code-from behave-zephyr-logger \
    behave-zephyr-logger syslog-ng-zephyr
```
