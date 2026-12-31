# BDD testing

## Overview

BDD (Behaviour-Driven Development) tests verify SolidSyslog end-to-end: a C program sends an
RFC 5424 syslog message over UDP, TCP, TLS or mutual TLS to a real syslog server, and Behave
(Python) asserts that the received message was parsed into the expected fields.

This catches conformance issues that unit tests cannot: syslog-ng's RFC 5424 parser is the test
oracle, so a malformed message that happens to match a byte-level expectation in a unit test will
fail here.

## Architecture

```text
                                  ┌──────────────┐
                                  │    Behave     │
                                  │  (container)  │
                                  └──┬────────┬──┘
                                     │ runs   │ reads
                                     ▼        │
                              ┌──────────────┐│
                              │  BDD target  ││
                              │    binary    ││
                              └──────┬───────┘│
                                     │        │
                            UDP 5514 / TCP 5514│
                            TLS 6514 / mTLS 6515
                                     │        │
                                     ▼        │
                              ┌──────────────┐│
                              │   syslog-ng  ││
                              │  (container) ││
                              └──────┬───────┘│
                                     │ writes │
                                     ▼        ▼
                              Bdd/output/received*.log
```

BDD targets pair with their own oracle so jobs and developers
switching containers never interfere. Each pair lives on its own
bridge network so the `syslog-ng` DNS alias is scoped per-pair;
see `Bdd/README.md` for the per-target compose
layout, the `BDD_TARGET` env-var contract, and FreeRTOS local
fault-finding tips.

| Target | Behave runner | Oracle |
|---|---|---|
| Linux | `behave-linux` | `syslog-ng-linux` |
| Linux, passthrough wiring | `behave-linux-passthrough` - the same binary with `--buffer passthrough`, which the `BDD_BUFFER` env var selects | `syslog-ng-linux` |
| Linux, on a network with IPv6 | `behave-linux-dualstack` - the same binary, with `BDD_ADDRESSING=dual-stack` to say the `@ipv6` scenarios can run | `syslog-ng-linux-dualstack`, on a network of its own that has IPv6 |
| Linux, wolfSSL | `behave-linux-wolfssl` - the target built over the wolfSSL pack | `syslog-ng-linux` |
| FreeRTOS (Plus-TCP) | `behave-freertos` (cross image carries QEMU + Behave) | `syslog-ng-freertos` (shared netns; QEMU slirp `10.0.2.2` reaches it on loopback) |
| FreeRTOS (lwIP Raw API) | `behave-freertos-lwip` | `syslog-ng-freertos-lwip`, same shape |
| FreeRTOS (lwIP Raw API), dual-stack addressing | `behave-freertos-lwip-dualstack` - the target built by the `freertos-cross-lwip-dualstack` preset, with `BDD_ADDRESSING` saying so to the harness | `syslog-ng-freertos-lwip-dualstack`, same shape, on a network that has IPv6; QEMU slirp `fec0::2` reaches it on loopback |
| CMSIS-RTOS2 (lwIP Sockets API) | `behave-cmsis-lwip` | `syslog-ng-cmsis-lwip`, same shape |
| CMSIS-RTOS2 (lwIP Sockets API), dual-stack addressing | `behave-cmsis-lwip-dualstack` - the target built by the `cmsis-cross-lwip-dualstack` preset, with `BDD_ADDRESSING` saying so to the harness | `syslog-ng-cmsis-lwip-dualstack`, same shape, on a network that has IPv6; QEMU slirp `fec0::2` reaches it on loopback |
| CMSIS-RTOS2 (lwIP Sockets API), wolfSSL | `behave-cmsis-lwip-wolfssl` | `syslog-ng-cmsis-lwip-wolfssl`, same shape |
| CMSIS-RTOS2 (lwIP Sockets API), with its store on raw flash | `behave-cmsis-lwip-norflash` - the target built by the `cmsis-cross-lwip-norflash` preset, running the `@store` scenarios and no others | `syslog-ng-cmsis-lwip-norflash`, same shape |
| Zephyr | `behave-zephyr` (the Zephyr image carries QEMU + Behave), running the scenarios the target's roles can meet | `syslog-ng-zephyr`, same shape |
| Zephyr, dual-stack addressing | `behave-zephyr-dualstack` - the target built with the board's dual-stack configuration file, with `BDD_ADDRESSING` saying so to the harness | `syslog-ng-zephyr-dualstack`, same shape, on a network that has IPv6; QEMU slirp `fec0::2` reaches it on loopback |
| Zephyr, IPv6 alone | `behave-zephyr-ipv6only` - the target built with the dual-stack configuration file and the IPv6-only one after it, running the `@ipv6` scenarios less those tagged `@dual_stack` | `syslog-ng-zephyr-dualstack` |
| Zephyr, with its store on raw flash | `behave-zephyr-norflash` - the same image, told in `BDD_TARGET_STORE_PATH` to keep its store on the flash, running the `@store` scenarios and no others | `syslog-ng-zephyr` |
| Zephyr, with the logger its Kconfig wires | `behave-zephyr-logger` - the application in `Bdd/Targets/ZephyrLogger`, running the `@kconfig_logger` scenarios and no others | `syslog-ng-zephyr` |
| Zephyr, with the store that logger's Kconfig wires | `behave-zephyr-logger-files` and `behave-zephyr-logger-flash` - the same application built with a store in files and with one on a flash partition, each running the `@kconfig_logger_store` scenarios of its own policy, and the `@kconfig_logger_tls` scenarios over TLS on the first and mutual TLS on the second, and no others | `syslog-ng-zephyr` |
| Zephyr on `native_sim`, with the logger its Kconfig wires | `behave-zephyr-native-sim`, `behave-zephyr-native-sim-files` and `behave-zephyr-native-sim-flash` - the same application's three builds for Zephyr's `native_sim` board, each a program of the Behave container running the scenarios its build for the emulated board runs | `syslog-ng-zephyr` |
| Windows | `behave` on the runner. `BDD_ADDRESSING=dual-stack`, which CI sets, adds the `@ipv6` scenarios | `otelcol-contrib` (no compose; runner-direct), which also listens on the IPv6 loopback address |
| VxWorks 6.4 | `behave` natively on the development machine, driving QEMU on a build machine through the VxWorks 6.4 runner (`Bdd/Targets/VxWorks64/Run-VxWorks64Bdd.ps1`) | `otelcol-contrib` on the development machine, on UDP and TCP 5514 (`Bdd/otel/config.vxworks64.yaml`) |
| FreeRTOS (lwIP Raw API) on the NUCLEO-F767ZI | `behave` natively on the development machine, driving the board over its serial port and resetting it through its debug probe (`Bdd/Targets/Boards/NucleoF767zi/Run-NucleoF767ziBdd.ps1 -Target lwip`) | `otelcol-contrib` on the development machine, on UDP and TCP 5514 (`Bdd/otel/config.vxworks64.yaml`) |
| CMSIS-RTOS2 (lwIP Sockets API) on the NUCLEO-F767ZI | The same, with `-Target cmsis` | The same |
| CMSIS-RTOS2 (lwIP Sockets API) on the NUCLEO-F767ZI, with its store on raw flash | The same, with `-Target cmsis-norflash` | The same |
| Either lwIP target on the NUCLEO-F767ZI, dual-stack addressing | The same, with `-Target lwip-dualstack` or `-Target cmsis-dualstack`, running `ipv6_collector.feature` alone | `otelcol-contrib` on the development machine, with its IPv6 listeners on every interface (`Bdd/otel/config.yaml`) |
| FreeRTOS (FreeRTOS-Plus-TCP) on the NUCLEO-F767ZI | The same, with `-Target plustcp` | The same |
| Zephyr on the NUCLEO-F767ZI | The same, with `-Target zephyr` | `otelcol-contrib` on the development machine, on UDP and TCP 5514 and on the TLS ports (`Bdd/otel/config.yaml`, listening on every interface) |
| Zephyr on the NUCLEO-F767ZI, with the logger its Kconfig wires | The same, with `-Target zephyr-logger`, and with `-Target zephyr-logger-flash` for the build with its store on a flash partition | The same |

The Linux BDD target binary is built in the `gcc` container but executed by Behave via
`subprocess.run`. Both services share the workspace mount, so `Bdd/output/received.log`
is visible to both syslog-ng (writer) and Behave (reader) without any network file
transfer. The FreeRTOS ELF is built in the cross image and run under
`qemu-system-arm` from inside the `freertos-target` service; Behave drives it
through the QEMU UART (`-serial stdio`).

### The raw flash store under QEMU

The QEMU machine has no flash. The CMSIS-RTOS2 target built with its store on
raw flash simulates one: a Winbond W25Q128JV in software, behind the SPI bus of
the SPI NOR flash pack, in `Bdd/Targets/Boards/Mps2An385/`. So the pack's own
driver runs in CI, reading the part's SFDP table as it does on a board, under
Core's flash block device and the block store.

The simulated part answers the table read from a real one. A program clears
bits and sets none, an erase sets a 4 KiB sector to ones, neither happens
without a write enable first, and the part is busy for a time afterwards. What
it holds is `solidsyslog-flash.img` in QEMU's working directory, which outlasts
a restart of the target as a part's contents outlast a reset, and which Behave
removes around each scenario.

It is a model and not the part. It has the timing and the electrical
behaviour of no real flash, and [What has been run on
hardware](#what-has-been-run-on-hardware) is where the same image meets one.

The Zephyr target needs no model of its own. Its store on raw flash is the
Zephyr pack's NOR flash over a partition of Zephyr's flash map, and under QEMU
the partition is on the flash driver Zephyr ships for semihosting, which keeps
a flash in the same `solidsyslog-flash.img`. That driver writes each byte it
is given over the one the file held, where a part clears bits and sets none,
so the lane proves the pack's flash and the block device over it and not that
a programmed byte can be programmed again.

## Key files

| File | Purpose |
|---|---|
| `Bdd/syslog-ng/syslog-ng.conf` | syslog-ng configuration - UDP, TCP, TLS and mutual-TLS sources, a TLS source the target cannot chain to, UDP, TCP and TLS sources over IPv6, key=value template output |
| `ghcr.io/cososo-ltd/behave` | GHCR image - Debian trixie + Python + Behave ([source](https://github.com/cososo-ltd/BehaveDocker)) |
| `Bdd/output/` | Shared directory - syslog-ng writes here, Behave reads |
| `Bdd/features/` | Gherkin feature files and step definitions |
| `Bdd/junit/stack-hwm.txt` | Written by a FreeRTOS run, under QEMU or on a board: the least stack the logging task and the Service task had left, in bytes, in each scenario that ends by quitting the target, then the least of each over the run. A scenario that shuts the target down or kills it to stand in for a power cut gives no figure. The run prints the same lines as it ends |
| `Bdd/Targets/Linux/main.c` | Linux BDD target: CircularBuffer + service pthread + SwitchingSender, or under `--buffer passthrough` a PassthroughBuffer with no service thread, the logger serviced on the thread that logs after each record. Accepts `--facility`, `--severity`, `--transport`, `--buffer`, `--app-name`, store-config flags, and `set host` / `set port` at its prompt; refuses a file store under passthrough, since nothing the application logs would reach it |
| `Bdd/Targets/CMakeLists.txt` | Builds the BDD target binary, linked against the SolidSyslog library |

## syslog-ng configuration

The syslog-ng config (`Bdd/syslog-ng/syslog-ng.conf`) declares four `syslog()` sources -
UDP and TCP on 5514, server-auth TLS on 6514, and mutual TLS (`peer-verify(required-trusted)`)
on 6515 - all parsing RFC 5424 natively. Every message is tee'd to both `received.log`
(catch-all) and a per-transport log file (`received_udp.log`, `received_tcp.log`,
`received_tls.log`, `received_mtls.log`) using a key=value template:

```text
PRIORITY=14 TIMESTAMP=2009-03-23T00:00:00+00:00 HOSTNAME=TestHost APP_NAME=TestApp PROCID=1234 MSGID=TestMsgId STRUCTURED_DATA= MSG=Test message
```

Three more sources listen over IPv6, on ports of their own: UDP and TCP on 5516 and
server-auth TLS on 6526, each with a log file of its own (`received_udp_ipv6.log`,
`received_tcp_ipv6.log`, `received_tls_ipv6.log`). Left to itself an IPv6 listener takes
an IPv4 sender as well, so the port a record arrived at does not say which network it
crossed. These three logs therefore lead each record with the address it came from,
`SOURCE=fd00::3`, and a step that claims IPv6 delivery reads that field.

The dual-stack runners' collectors are set to refuse IPv4 at these ports
(`net.ipv6.bindv6only` in `ci/docker-compose.bdd.yml`). The collector's name has an
address in each family, and at these ports it then answers only at its IPv6 one, which
is where `collector_second_address.feature` sends.

### Important syslog-ng behaviours

These are deliberate syslog-ng design choices, not bugs:

| Behaviour | Detail |
|---|---|
| **`keep-hostname(yes)`** | Required in the source config. Without it, syslog-ng replaces the RFC 5424 HOSTNAME field with the sender's transport-level IP address. `$HOST` then reflects the parsed payload hostname; `$HOST_FROM` always contains the sender IP regardless. |
| **Timestamp reformat** | syslog-ng normalises timestamps via `$ISODATE`. A sent value of `...T00:00:00.000Z` will appear as `...T00:00:00+00:00`. |
| **Nil structured data** | The RFC 5424 nil value `-` for SDATA produces an empty string in `$SDATA`, not `-`. |
| **MSG leading space** | BSD syslog convention may prepend a space to the message body. Step definitions should use `.strip()`. |

### flush_lines(1)

The destination uses `flush_lines(1)` so that each message is written to disk immediately.
This avoids flaky BDD tests that poll for output before the buffer is flushed.

## Reconfiguring syslog-ng from Behave

The `syslog-ng` and `behave` containers share a named Docker volume (`syslog-ng-ctl`) mounted
at `/var/lib/syslog-ng`. This exposes syslog-ng's Unix control socket to the behave container,
allowing Behave to trigger a config reload without SSH or `docker compose exec`.

Since the syslog-ng config file is bind-mounted from the workspace (`Bdd/syslog-ng/syslog-ng.conf`),
Behave can write a new config to that path via the shared workspace mount and then reload:

```python
import socket

sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
sock.connect("/var/lib/syslog-ng/syslog-ng.ctl")
sock.sendall(b"RELOAD\n")
response = sock.recv(1024)  # b'OK Config reload successful\n.\n'
sock.close()
```

This is exercised by scenarios that need a different syslog-ng source configuration, for
example, the TLS and mTLS scenarios swap in tighter `peer-verify` settings and reload without
restarting the container.

## Feature tags

Features are tagged by capability, what the system under test must provide for the
scenario to be meaningful. Runners declare which capabilities they have by excluding the
tags they lack. This lets us add new runners (Windows, bare-metal RTOS, TLS-only client,
etc.) without rewriting feature tags.

| Tag | Meaning |
| --- | --- |
| `@udp` | Needs UDP transport |
| `@tcp` | Needs TCP transport (RFC 6587 framing) |
| `@tls` | Needs TLS transport (RFC 5425, server-auth). Excluded on VxWorks 6.4, which carries no TLS, and on every NUCLEO-F767ZI image but the Zephyr ones, where it has not been run yet. |
| `@mtls` | Needs mutual TLS (client cert + key) |
| `@buffered` | Needs a buffered wiring (CircularBuffer + service thread) beyond the single-task PassthroughBuffer path - a file-backed block store, a switching sender, a buffer to fill, or a record Service holds through an outage. Every target binary carries a buffered wiring; the one runner that excludes it is `behave-linux-passthrough`, which runs everything else over the passthrough wiring. TLS and mTLS do not carry `@buffered`, because the OTel oracle provides TLS receivers (Windows otelcol-contrib listens on 6514 / 6515 with `client_ca_file` for mTLS). |
| `@passthrough` | Asserts what only the passthrough wiring does: a record the sender could not take is lost, and the logger's report of it lands once the sender recovers. Run on `behave-linux-passthrough` alone; every other runner excludes it. |
| `@ipv6` | Needs a target that can reach a destination over IPv6, and a network between it and the oracle that has IPv6. Run on `behave-linux-dualstack`, `behave-freertos-lwip-dualstack`, `behave-cmsis-lwip-dualstack`, `behave-zephyr-dualstack` and `behave-zephyr-ipv6only`, by the Windows job, and by the two dual-stack images' runs on the NUCLEO-F767ZI. `environment.py` skips it wherever `BDD_ADDRESSING` is not `dual-stack`, so a runner's tag filter need not name it; the QEMU runners' filters do, because they select scenarios by transport and would otherwise leave these out. |
| `@dual_stack` | Needs a target that can reach a destination of either family: the scenario moves the device between an IPv4 collector and an IPv6 one, or sends to a name that has an address in each. Carried beside `@ipv6`, and excluded on `behave-zephyr-ipv6only`, whose target has no IPv4. |
| `@store` | Needs file-backed `SolidSyslogBlockStore` capability in the target (write blocks to disk, replay across restart, threshold callbacks). Carried alongside `@tcp @buffered` on the store-and-forward / capacity / power-cycle / block-lifecycle features. Run on every target - Linux and Windows over `SolidSyslogPosixFile` / `SolidSyslogWindowsFile`, the QEMU targets over `SolidSyslogPlusFatFile` (FreeRTOS-Plus-TCP), `SolidSyslogFatFsFile` (lwIP Raw API), `SolidSyslogLittleFsFile` (CMSIS-RTOS2) and `SolidSyslogZephyrFsFile` (Zephyr), VxWorks 6.4 over `SolidSyslogVxWorks64File`, and the targets on the NUCLEO-F767ZI, on media the harness wipes before each of these scenarios: FreeRTOS (lwIP Raw API) over `SolidSyslogFatFsFile` and FreeRTOS (FreeRTOS-Plus-TCP) over `SolidSyslogPlusFatFile`, both on a MicroSD card, and CMSIS-RTOS2 over `SolidSyslogLittleFsFile` on a W25Q128 flash. The CMSIS-RTOS2 target is also built with its store directly on NOR flash, over `SolidSyslogNorFlashBlockDevice` and no file class: on the NUCLEO-F767ZI's W25Q128, and under QEMU on [a part the target simulates](#the-raw-flash-store-under-qemu). The Zephyr target keeps its store directly on NOR flash too, in the one image, over the same block device and `SolidSyslogZephyrNorFlash`: under QEMU on the flash Zephyr's semihosting driver keeps. |
| `@host_store` | Needs the target's store on the host's filesystem, where a step can spoil the store's path before the target starts, or corrupt a stored record between runs. Run on Linux and Windows; excluded on the QEMU targets, VxWorks 6.4 and the NUCLEO-F767ZI, whose store media the harness cannot reach. |
| `@host_buffer` | Needs a buffer a step can fill from the prompt in one burst while the sender is down, so the discard policy on the buffer, and on the record Service holds, shows at the collector. Run on Linux and Windows; excluded on the QEMU targets, VxWorks 6.4 and the NUCLEO-F767ZI, whose buffers the harness does not fill. |
| `@rtc` | Scenario assumes a real-time clock with synchronised wall-clock time - asserts a known absolute TIMESTAMP. Run on Linux and Windows, and on VxWorks 6.4, the NUCLEO-F767ZI and the Zephyr target under QEMU, each with its clock set by the harness; excluded on the FreeRTOS and CMSIS-RTOS2 targets under QEMU, which model a no-RTC product per RFC 5424 section 6.2.3.1. |
| `@no_rtc` | Scenario asserts the no-RTC product behaviour over the wire (`tzKnown="0"`, `isSynced="0"`). Run on the FreeRTOS and CMSIS-RTOS2 targets under QEMU; excluded on Linux, Windows, VxWorks 6.4, the NUCLEO-F767ZI and the Zephyr target. The complementary pair of `@rtc`. |
| `@requires_message_size_1500` | Scenario requires `SOLIDSYSLOG_MAX_MESSAGE_SIZE` to be at least 1500 bytes - used by the UDP path-MTU clipping feature, which has to drive an oversized payload through the stack's refusal of it. The library default is below that by design, so the Linux and Windows targets are built against the tunable override that supplies it (`tunable-override-debug` / `msvc-tunable-override`), and the Zephyr target sets it in its `prj.conf`; the FreeRTOS and CMSIS-RTOS2 targets under QEMU run at the default, so the gate skips the feature there. |
| `@hmac` | Needs an HMAC-SHA256 at-rest policy wired in the target, so a record sealed on write is verified on replay-read. Carried alongside `@store`, and excluded on VxWorks 6.4, which carries no TLS library to provide the policy. |
| `@aesgcm` | Needs an AES-256-GCM at-rest policy wired in the target - authenticated encryption rather than integrity alone. Carried alongside `@store`, and excluded on VxWorks 6.4, which carries no TLS library to provide it. |
| `@pins` | Needs a TLS stream that authorises a peer by certificate fingerprint. |
| `@cipher` | Needs a TLS stream that takes a cipher policy. Excluded on the Zephyr target, whose stream does not. |
| `@tls13` | Scenario asserts the handshake against a server that refuses everything below TLS 1.3, so delivery alone proves the version negotiated. |
| `@isolated_caller` | Needs a caller the target's kernel isolates from the logger, which logs through a Channel. Run on Linux, whose caller is a second process, and selected for the Zephyr target, under QEMU and on the NUCLEO-F767ZI, whose caller is a thread in user mode; excluded by name on Windows, and left out by every other runner's transport tags, which the feature does not carry. |
| `@caller_memory_fault` | Needs a caller that can hand the channel memory it cannot read, and a kernel that ends the caller for it. Carried alongside `@isolated_caller`, and excluded on Linux, whose caller sends its request by value. |
| `@channel_loss` | Needs a channel that can lose a request before it reaches the logger, and a caller that can outrun the logger. Run on Linux, excluded by name on Windows, and left out by every other runner's transport tags, which the feature does not carry. |
| `@collector_unknown` | Needs a target that can be told to forget its collector, and holds its records until it is named again, by its name and at either of the syslog-ng oracle's UDP ports. Excluded on Linux and Windows, whose targets always have one, and on the NUCLEO-F767ZI, which has no DNS to look the collector's name up. |
| `@application_sd` | Needs a target whose application adds structured data of its own to every record, which only the Zephyr application whose logger the pack creates from Kconfig does. Carried alongside `@kconfig_logger`, and excluded on Linux and Windows. |
| `@kconfig_logger` | Runs on the Zephyr application whose logger the pack creates from Kconfig, in its build with no store, whose runners select no other tag. A scenario carries it where the application can be told everything the scenario needs while it runs: its transports, its collector and its message. |
| `@kconfig_logger_store` | Runs on that application's two builds with a store. Each leaves out the scenarios of the other's at-rest policy, by `@hmac` or `@aesgcm`. |
| `@kconfig_logger_tls` | Runs on the same two builds, which have TLS as well: the build with its store in files runs the scenarios without `@mtls`, and the build with its store on flash those with it. |

Rollout markers are also used (temporary; remove once the scenario passes):

| Tag | Meaning |
| --- | --- |
| `@wip` | Skip everywhere - work in progress. Not currently in use on any scenario. |
| `@windows_wip` | Skip on Windows only - should work but not yet verified. Currently on the oversize scenario in `udp_mtu.feature` and its IPv6 twin in `ipv6_collector.feature`. |
| `@vxworks64wip` | Skip on the VxWorks 6.4 target only - the scenario needs a capability that target does not have yet, and loses the tag when the story that adds it lands. |
| `@nucleof767ziwip` | Skip on the NUCLEO-F767ZI only - the scenario needs a capability the board does not have yet, and loses the tag when the story that adds it lands. Not currently in use on any scenario. |

Which runner excludes which tags is set on each Behave service's `command` in
`ci/docker-compose.bdd.yml`, on the Windows step in `.github/workflows/ci.yml`, and
in the two run scripts, `Bdd/Targets/VxWorks64/Run-VxWorks64Bdd.ps1` and
`Bdd/Targets/Boards/NucleoF767zi/Run-NucleoF767ziBdd.ps1`. Read
the filters there rather than from a copy here: a runner is added or a tag retired by
editing those files, and a table restating them is wrong the moment one changes.

## What has been run on hardware

The cross BDD targets run under QEMU in CI. They have also been run on one
board, ST's NUCLEO-F767ZI (STM32F767ZI, Cortex-M7), from a development machine.
CI builds the board's images and runs none of them. Each run is made by hand
against the target checklist in `Bdd/Targets/Boards/NucleoF767zi/README.md` and
recorded on the pull request.

| Target on the board | Network | Store |
|---|---|---|
| FreeRTOS (lwIP Raw API) | The on-board Ethernet MAC and PHY, over ST's HAL driver | FatFs on a MicroSD card, over SPI |
| CMSIS-RTOS2 (lwIP Sockets API) | The same | LittleFS on a W25Q128 NOR flash, over SPI |
| CMSIS-RTOS2 (lwIP Sockets API), a second image | The same | The block store directly on that flash, with no filesystem |
| FreeRTOS (FreeRTOS-Plus-TCP) | The same, under the network interface FreeRTOS-Plus-TCP ships for the STM32 MACs | FreeRTOS-Plus-FAT on the MicroSD card |
| Zephyr | The same, under Zephyr's own driver | FAT on the MicroSD card, LittleFS on the W25Q128 flash, or the block store directly on a partition of that flash, each under Zephyr's own drivers |

On each:

- The UDP, TCP and store scenarios pass, and the `@rtc` scenarios against the
  board's real-time clock. [Feature tags](#feature-tags) lists what is excluded.
- 10,000 messages over UDP and 10,000 over TCP arrive once each and in order,
  and 2,000 over each do so through the store.

On the Zephyr image the store's scenarios and its 2,000 messages were run on
each of its media, and the TLS and mutual-TLS scenarios pass.

The two lwIP targets were also built for IPv4 and IPv6, and on each the
scenarios that send to a collector at its IPv6 address pass, over UDP, TCP and
TLS.

On every image but the second CMSIS-RTOS2 one, with the network cable removed
and replaced, the target reports the link down and up, and a message sent
afterwards arrives. The second CMSIS-RTOS2 image has the network code of the
first, and the cable was not pulled on it.

Not run on the board:

- TLS, on any image but the Zephyr one, beyond the one record sent over it to
  an IPv6 collector. It is linked in each, and the images built over the
  board's own code do not have its hardware random number generator wired in.
- Loss of power during a write. The scenarios that stand in for a power cut
  shut the target down cleanly and reset it, and the media stay powered.
- Flash or card wear over a product's life. The runs are minutes long, on one
  card and one flash part.

## Two oracles, one step file

Step definitions read the active oracle from `ORACLE_FORMAT`:

| Oracle | `ORACLE_FORMAT` | `RECEIVED_LOG` default | Runs on |
| --- | --- | --- | --- |
| syslog-ng (key=value text) | `syslog-ng` | `Bdd/output/received.log` | Linux container |
| OTel Collector Contrib (JSON Lines) | `otel-jsonl` | `Bdd/output/received.jsonl` | Windows native, and the VxWorks 6.4 and NUCLEO-F767ZI runs from the development machine |

The OTel config (`Bdd/otel/config.yaml`) has the same three IPv6 listeners as the syslog-ng
one, at the same ports, on the IPv6 loopback address alone, writing
`received_udp_ipv6.jsonl`, `received_tcp_ipv6.jsonl` and `received_tls_ipv6.jsonl`. Those
receivers record each sender's address, which the parser gives as the same `SOURCE` field.
Its other listeners are on `127.0.0.1` alone, so there `collector_second_address.feature`
sends to `localhost` at the ordinary ports. That relies on Windows giving `::1` first for
the name, which the step checks before it sends.

`parse_oracle_line` dispatches to the right parser; both produce the same flat field dict
(`PRIORITY`, `TIMESTAMP`, `HOSTNAME`, `APP_NAME`, `PROCID`, `STRUCTURED_DATA`, ...) so the
`Then` steps don't need to know which oracle is in use. The OTel parser re-renders the SD-ELEMENT
back into RFC 5424 wire form via `_render_otel_structured_data` so the structured-data scenarios
run cross-platform against the same assertions.

## Local Windows BDD setup

Prerequisites: Python 3.13+ on `PATH` (`winget install Python.Python.3.13`), MSVC + vcpkg
for the `msvc-tunable-override` build.

> Shell: the recipe below uses bash syntax (background `&`, inline `VAR=value command`).
> Run it from Git Bash for Windows, which ships with the Git installer that's already
> required for this repo. PowerShell users either translate (`Start-Process` for backgrounding,
> `$env:VAR = "..."` for env vars) or invoke `bash -c "..."`.

```pwsh
# 1. Install behave (pinned version matches the Linux container image)
pip install -r Bdd/requirements.txt

# 2. Download otelcol-contrib (pinned version, SHA-256 verified)
powershell -ExecutionPolicy Bypass -File Bdd/otel/Install-OtelCollector.ps1

# 3. Build the Windows example
cmake --preset msvc-tunable-override
cmake --build --preset msvc-tunable-override --target SolidSyslogBddTarget

# 4. Start the OTel oracle (binds 127.0.0.1:5514 udp+tcp, 6514 tls, 6515 mtls,
#    and [::1]:5516 udp+tcp, 6526 tls)
./Bdd/otel/bin/otelcol-contrib.exe --config=Bdd/otel/config.yaml &

# 5. Run the Windows-eligible scenarios. BDD_ADDRESSING=dual-stack adds the
#    @ipv6 ones
BDD_ADDRESSING=dual-stack \
EXAMPLE_BINARY=build/msvc-tunable-override/Bdd/Targets/Debug/SolidSyslogBddTarget.exe \
RECEIVED_LOG=Bdd/output/received.jsonl \
ORACLE_FORMAT=otel-jsonl \
behave --tags='not @wip and not @windows_wip and not @no_rtc and not @passthrough and not @isolated_caller and not @channel_loss and not @collector_unknown and not @application_sd' Bdd/features/
```

If port 5514 is busy, stop the dev-container's syslog-ng:
`docker compose -f .devcontainer/docker-compose.yml stop syslog-ng-linux`

## Test isolation

Behave uses line-count tracking for test isolation. The `Given` step records the current line
count of `received.log`, and the `When` step waits for a new line to appear before parsing it.
This avoids restarting the syslog-ng container between scenarios.

## Running BDD tests locally

From WSL or a host terminal (not inside the devcontainer):

```bash
# Start the Linux oracle
docker compose -f .devcontainer/docker-compose.yml up -d syslog-ng-linux

# Build the example binary (inside the gcc container)
docker compose -f .devcontainer/docker-compose.yml exec gcc \
    cmake --preset tunable-override-debug
docker compose -f .devcontainer/docker-compose.yml exec gcc \
    cmake --build --preset tunable-override-debug --target SolidSyslogBddTarget

# Run Behave
docker compose -f .devcontainer/docker-compose.yml run --rm behave-linux \
    behave Bdd/features/ --tags='not @wip and not @no_rtc and not @passthrough and not @caller_memory_fault and not @collector_unknown and not @application_sd'

# The same over the passthrough wiring
docker compose -f .devcontainer/docker-compose.yml run --rm -e BDD_BUFFER=passthrough behave-linux \
    behave Bdd/features/ --tags='not @wip and not @no_rtc and not @buffered and not @caller_memory_fault and not @collector_unknown and not @application_sd'

# The same on a network that has IPv6, with the @ipv6 scenarios. The
# devcontainer's network has none, so this is CI's pair, which brings its own
# oracle and network
docker compose -f ci/docker-compose.bdd.yml run --rm behave-linux-dualstack
```

For the QEMU targets (cross-build the ELF, then run Behave via QEMU
inside `freertos-target`), see `Bdd/README.md`.

## Verifying syslog-ng manually

To send a test message and check that syslog-ng is receiving and parsing correctly:

```bash
echo '<14>1 2009-03-23T00:00:00.000Z TestHost TestApp 1234 TestMsgId - Test message' \
    | nc -u -w1 localhost 5514

cat Bdd/output/received.log
```

If the file is not created, check that:

1. The syslog-ng container is running: `docker compose -f .devcontainer/docker-compose.yml ps`
2. The config is mounted correctly: `docker compose -f .devcontainer/docker-compose.yml exec syslog-ng-linux cat /etc/syslog-ng/syslog-ng.conf`
3. After editing `syslog-ng.conf`, reload the config, either via the control socket (see above) or by recreating the container: `docker compose -f .devcontainer/docker-compose.yml rm -sf syslog-ng-linux && docker compose -f .devcontainer/docker-compose.yml up -d syslog-ng-linux`
