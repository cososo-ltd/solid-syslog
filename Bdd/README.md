# BDD scenarios

Gherkin features under `features/` are driven by [Behave](https://behave.readthedocs.io/)
against a `syslog-ng` or `otelcol-contrib` oracle. The
same feature files run on every target — the active runner is selected by the
`BDD_TARGET` environment variable, which `features/environment.py` reads in
`before_all` and dispatches via `features/steps/target_driver.py`.

| `BDD_TARGET` | Built by | Driven as | Oracle |
|---|---|---|---|
| `linux` (default) | `tunable-override-debug` | native subprocess | `syslog-ng-linux` |
| `windows` | `msvc-tunable-override` | native subprocess | `otelcol-contrib` |
| `mps2-an385` | `freertos-cross`, unless `EXAMPLE_BINARY` names another image | `qemu-system-arm` | `syslog-ng-freertos`, or that image's own |
| `native-sim` | `west build` for Zephyr's `native_sim` board | a program of the machine Behave runs on | `syslog-ng-zephyr` |
| `nucleo-f767zi` | a NUCLEO-F767ZI preset, flashed to the board by [its runner](Targets/Boards/NucleoF767zi/README.md#running-the-bdd-scenarios) | the board's serial port | `otelcol-contrib` on the development machine |
| `vxworks64` | the VxWorks 6.4 runner, on a build machine | QEMU (Malta) on that machine, its console over TCP | `otelcol-contrib` on the development machine |

An RTOS target is named by the board its image runs on, whatever the RTOS.
`mps2-an385` is the machine QEMU emulates, and every image cross-built for it
is driven the same way: `EXAMPLE_BINARY` names the one to run.

`environment.py` resolves each target's binary from these builds. Build the preset
for your target, or set `EXAMPLE_BINARY` to a path of your own.

Each BDD target pairs with its own oracle service so jobs (and developers
switching containers) never interfere — see [`docs/containers.md`](../docs/containers.md)
for the compose layout.

## Tags

Authoritative reference: [`docs/bdd.md`](../docs/bdd.md#feature-tags). Quick recap below.

| Tag | Meaning |
|---|---|
| `@udp` / `@tcp` / `@tls` / `@mtls` | Transport-specific scenario; CI jobs filter by these. |
| `@buffered` | Needs a buffered wiring (CircularBuffer / service thread) beyond single-task PassthroughBuffer. Excluded only by `behave-linux-passthrough`. |
| `@passthrough` | Asserts what only the passthrough wiring does. Run by `behave-linux-passthrough` alone. |
| `@ipv6` | Needs a target that can reach a destination over IPv6, on a network that has IPv6. Run by `behave-linux-dualstack`, `behave-freertos-lwip-dualstack`, `behave-cmsis-lwip-dualstack`, `behave-zephyr-dualstack` and `behave-zephyr-ipv6only`, and by the Windows job; skipped at run time wherever `BDD_ADDRESSING` is not `dual-stack`. |
| `@dual_stack` | Needs a target that can reach a destination of either family. Excluded by `behave-zephyr-ipv6only`. |
| `@store` | Needs file-backed `SolidSyslogBlockStore` capability (write blocks, replay, threshold callbacks). Run on every target. |
| `@requires_message_size_1500` | Needs `SOLIDSYSLOG_MAX_MESSAGE_SIZE >= 1500` — only the UDP path-MTU clipping feature. The authoritative entry names the runners that supply it. |
| `@windows_wip` | Skipped on the Windows runner (typically OS-specific behaviour the OTel oracle doesn't model). |
| `@rtc` | Scenario assumes the device has an RTC and synchronised wall-clock time. Run on Linux/Windows (which have both), and on VxWorks 6.4, the NUCLEO-F767ZI and the Zephyr target under QEMU (whose harness sets the clock). Skipped on the FreeRTOS and CMSIS-RTOS2 targets under QEMU, which model a no-RTC product per RFC 5424 section 6.2.3.1. |
| `@no_rtc` | Scenario asserts the no-RTC product behaviour over the wire (`tzKnown="0"`, `isSynced="0"`). Run on the FreeRTOS and CMSIS-RTOS2 targets under QEMU. Skipped on Linux/Windows, VxWorks 6.4, the NUCLEO-F767ZI and the Zephyr target. The NILVALUE TIMESTAMP itself is not asserted via the oracle — syslog-ng silently substitutes receipt time for `${ISODATE}` / `${S_ISODATE}` when the wire timestamp is NILVALUE — so that case is covered by formatter unit tests. |
| `@vxworks64wip` | Skipped on the VxWorks 6.4 target until the capability the scenario needs lands. |
| `@wip` | Globally skipped on every runner. Not currently in use on any scenario. |

## Running locally

### Linux (host development)

From inside the `gcc` devcontainer:

```bash
behave Bdd/features/syslog.feature              # one feature
behave --tags='not @wip and not @no_rtc and not @passthrough and not @caller_memory_fault and not @collector_unknown and not @application_sd' Bdd/features/   # full Linux suite
BDD_BUFFER=passthrough behave --tags='not @wip and not @no_rtc and not @buffered and not @caller_memory_fault and not @collector_unknown and not @application_sd' Bdd/features/   # the passthrough lane
```

The target binary and oracle path default to the values
`environment.before_all` sets for `BDD_TARGET=linux`; no env vars needed.

### FreeRTOS-on-QEMU

Switch the devcontainer service to `freertos-target` (see
[`docs/containers.md`](../docs/containers.md) — switch the `service:` line in
`.devcontainer/devcontainer.json` and rebuild). After rebuild, build the ELF
once and run Behave from inside the container:

```bash
cmake --preset freertos-cross
cmake --build --preset freertos-cross --target SolidSyslogBddTarget
behave --tags='not @wip and not @rtc and not @windows_wip and not @host_store and not @host_buffer and not @passthrough and (@udp or @tcp or @tls or @mtls)' Bdd/features/
```

`BDD_TARGET=mps2-an385` and `EXAMPLE_BINARY=build/freertos-cross/...` are
preset on the service so Behave dispatches to the QEMU driver
automatically. The driver spawns `qemu-system-arm -M mps2-an385 -serial
stdio …` and pipes `set` / `send` / `quit` over the UART; the QEMU
guest's slirp gateway `10.0.2.2` reaches the paired `syslog-ng-freertos`
oracle on the shared loopback.

#### Fault-finding tips

- **No prompt within 30 seconds**: the `SolidSyslog>` prompt is printed by
  the FreeRTOS interactive task, which the IP-network event hook only
  spawns once `eNetworkUp` fires. Add `-d guest_errors` to the QEMU args
  (in `target_driver.py::_QEMU_BASE_ARGS`) to surface CPU exceptions, or
  detach the same QEMU command from Behave and drive it manually:

  ```bash
  qemu-system-arm -M mps2-an385 -m 16M -display none -serial mon:stdio \
      -icount shift=auto,sleep=on,align=off \
      -netdev user,id=net0 -net nic,netdev=net0,model=lan9118 \
      -semihosting-config enable=on,target=native \
      -kernel build/freertos-cross/Bdd/Targets/FreeRtos/SolidSyslogBddTarget.elf
  ```

- **Oracle is silent**: confirm the syslog-ng-freertos service is
  healthy (`docker compose ps`), and that the host you're testing
  resolves under the shared netns. Slice 3b.1.5's ARP-priming work
  means the very first datagram is delivered, but a stale slirp NAT
  table on a long-running compose network has been observed to
  swallow packets — `docker compose down -v` then up.
- **Want a quick frame inspection**: `cat Bdd/output/received.log`
  inside the freertos pair gives the parsed frame in
  `key=value` form (the syslog-ng template in
  `Bdd/syslog-ng/syslog-ng.conf`).
- **`nc localhost 5514` from the host won't reach `syslog-ng-freertos`.**
  Unlike `syslog-ng-linux`, the freertos oracle exposes no host ports
  — `freertos-target` reaches it via the shared netns on the pair's
  loopback. To send a probe frame manually, run inside the container:
  `docker compose exec freertos-target nc -u 127.0.0.1 5514`.

### VxWorks 6.4 (QEMU on a build machine)

Run `Bdd\Targets\VxWorks64\Run-VxWorks64Bdd.ps1` on the development machine.
What it needs, and what it does, is in
[its README](Targets/VxWorks64/README.md#running-the-bdd-scenarios).

### NUCLEO-F767ZI (a board on the development machine)

Run `Bdd\Targets\Boards\NucleoF767zi\Run-NucleoF767ziBdd.ps1` on the
development machine, with the board attached. What it needs, and what it does,
is in
[the board's README](Targets/Boards/NucleoF767zi/README.md#running-the-bdd-scenarios).

## Running in CI

| Job | Compose pair |
|---|---|
| `bdd-linux-openssl-syslogng` | `syslog-ng-linux` + `behave-linux` |
| `bdd-linux-openssl-syslogng-passthrough` | `syslog-ng-linux` + `behave-linux-passthrough` (the same binary under `--buffer passthrough`) |
| `bdd-linux-openssl-syslogng-dualstack` | `syslog-ng-linux-dualstack` + `behave-linux-dualstack` (the same binary, on a network with IPv6) |
| `bdd-linux-wolfssl-syslogng` | `syslog-ng-linux` + `behave-linux-wolfssl` (the Linux target over the wolfSSL pack) |
| `bdd-freertos-plustcp-mbedtls-plusfat-syslogng` | `syslog-ng-freertos` + `behave-freertos` (cross image w/ QEMU + Behave) |
| `bdd-freertos-lwipraw-mbedtls-fatfs-syslogng` | `syslog-ng-freertos-lwip` + `behave-freertos-lwip` |
| `bdd-freertos-lwipraw-mbedtls-fatfs-syslogng-dualstack` | `syslog-ng-freertos-lwip-dualstack` + `behave-freertos-lwip-dualstack` (the target on a stack with both families, on a network with IPv6) |
| `bdd-cmsisrtos-lwipsocket-mbedtls-littlefs-syslogng` | `syslog-ng-cmsis-lwip` + `behave-cmsis-lwip` |
| `bdd-cmsisrtos-lwipsocket-mbedtls-littlefs-syslogng-dualstack` | `syslog-ng-cmsis-lwip-dualstack` + `behave-cmsis-lwip-dualstack` (the target built to reach either family, on a network with IPv6) |
| `bdd-cmsisrtos-lwipsocket-wolfssl-littlefs-syslogng` | `syslog-ng-cmsis-lwip-wolfssl` + `behave-cmsis-lwip-wolfssl` |
| `bdd-cmsisrtos-lwipsocket-mbedtls-norflash-syslogng` | `syslog-ng-cmsis-lwip-norflash` + `behave-cmsis-lwip-norflash` (the `@store` scenarios only) |
| `bdd-zephyr-syslogng` | `syslog-ng-zephyr` + `behave-zephyr` (the Zephyr image) |
| `bdd-zephyr-syslogng-dualstack` | `syslog-ng-zephyr-dualstack` + `behave-zephyr-dualstack` (the target built with both families, on a network with IPv6) |
| `bdd-zephyr-syslogng-ipv6only` | `syslog-ng-zephyr-dualstack` + `behave-zephyr-ipv6only` (the target built with IPv6 alone; the `@ipv6` scenarios that need one family) |
| `bdd-zephyr-norflash-syslogng` | `syslog-ng-zephyr` + `behave-zephyr-norflash` (the `@store` scenarios only) |
| `bdd-zephyr-logger-syslogng` | `syslog-ng-zephyr` + `behave-zephyr-logger`, `behave-zephyr-logger-files` and `behave-zephyr-logger-flash` in turn |
| `bdd-zephyr-native-sim-syslogng` | `syslog-ng-zephyr` + `behave-zephyr-native-sim`, `behave-zephyr-native-sim-files` and `behave-zephyr-native-sim-flash` in turn |
| `bdd-windows-openssl-otel` | runner-direct (no compose); spawns `otelcol-contrib.exe` directly, and runs every Windows-eligible feature, the `@ipv6` scenarios included |

Each QEMU job depends on its cross-build job (`build-freertos-plustcp-mbedtls-plusfat`,
`build-freertos-lwipraw-mbedtls-fatfs`, `build-freertos-lwipraw-mbedtls-fatfs-dualstack`,
`build-cmsisrtos-lwipsocket-mbedtls-littlefs`,
`build-cmsisrtos-lwipsocket-mbedtls-littlefs-dualstack`,
`build-cmsisrtos-lwipsocket-wolfssl-littlefs`,
`build-cmsisrtos-lwipsocket-mbedtls-norflash`, `build-zephyr`) to upload the BDD target
ELF as an artifact, and downloads it before `docker compose up`.
