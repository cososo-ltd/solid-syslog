# Zephyr BDD target

The BDD target for Zephyr: the pipeline the other RTOS targets share, in
`Bdd/Targets/Common/`, over the Zephyr pack. It sends over UDP, TCP, TLS and
mutual TLS, addresses the collector by name, and takes its time from Zephyr's realtime
clock, which the harness sets. Its store is in files on LittleFS, through the
pack's file class, sealed or encrypted through the pack's PSA Crypto policies
where a scenario asks. Its TLS sender registers the test credentials with
Zephyr and draws a new stream from the pack when the harness changes a TLS
setting. The harness leaves out the scenarios tagged `@pins` or `@cipher`,
which the pack's stream does not offer.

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
| `CMakeLists.txt` | Names this repository as a Zephyr module, finds Zephyr through `ZEPHYR_BASE` and adds the pipeline's sources and this directory's to the `app` target Zephyr defines. It also writes the harness's mirror of the message size, and the record of what the build compiled against |
| `prj.conf` | The Kconfig settings for every board: which parts of Zephyr are built in, such as networking and sockets, and the library with the tunables set for it |
| `boards/mps2_an385.conf` | The settings for one board, merged over `prj.conf` when that board is built. Zephyr finds the file by the board's name |
| `main.c` | The sender over the Zephyr pack, and the pack's hostname callback |
| `BddTargetBoard.c` | The pipeline's board seam over Zephyr: the console, the end of a run, and Zephyr's fatal error handler |
| `BddTargetBoardClock.c` | The board seam's clock: Zephyr's realtime clock, set by `set time` and read through the pack's clock callback |
| `BddTargetStore.c` | The pipeline's store seam: LittleFS mounted at `/lfs` over the disk, and the pack's file class |
| `BddTargetDisk.c` | The disk on a machine with none: a file on the host, behind Zephyr's disk-access API |
| `Stdio.c` | The C library's standard streams, joined to the console a line at a time |

The pipeline's OS seam for Zephyr is `Bdd/Targets/Common/BddTargetOsPrimitives_Zephyr.c`,
beside the other kernels' implementations.

The board is named when building, with `west build -b mps2/an385`, and what
hardware it has comes from the devicetree Zephyr ships for it. The console's
UART and the Ethernet controller are found there and not in this directory.

The library reaches the application as a Zephyr module. `CMakeLists.txt` adds
the repository's root to `EXTRA_ZEPHYR_MODULES`, Zephyr reads
`zephyr/module.yml` there, and `CONFIG_SOLIDSYSLOG=y` in `prj.conf` builds Core
and the Zephyr pack and puts their headers on the include path.
[Adding it to your build](../../../docs/build-integration.md#zephyr) describes
the module.

Zephyr itself is not in this repository. The `zephyr` image carries a west
workspace at one pinned release, and
[its repository](https://github.com/cososo-ltd/ZephyrDocker) says how to make
the same workspace outside a container.

## Under QEMU

The board is QEMU's `mps2-an385` machine, the one the other cross targets run
on, and the harness launches it with the same arguments, from
`Bdd/features/steps/target_driver.py`. To the harness it is one more image
for that board: the runner sets `BDD_TARGET=mps2-an385` and names this
target's ELF.

- The network is the machine's emulated LAN9118 on QEMU's user-mode network,
  which `CONFIG_NET_QEMU_USER` selects. The target has the address QEMU gives
  a guest, with QEMU's gateway as its route out.
- The collector is addressed by its name, `syslog-ng`. The target asks QEMU's
  DNS server at 10.0.2.3, which passes the question to the resolver of the
  container QEMU runs in, and sends to the address that comes back.
- The harness sets the clock with `set time` before a scenario's own
  settings, and expects the HOSTNAME the runner names in
  `BDD_TARGET_HOSTNAME`, which is the target's `CONFIG_NET_HOSTNAME`.
- The machine has no entropy device, and Zephyr's network stack draws its port
  numbers from one, so the board's settings enable Zephyr's test generator.
  Zephyr warns at every build that it is not secure, which is true and is
  accepted for an emulated board. The PSA provider seeds from the same
  generator, so the AES-256-GCM policy's nonces are not random here.
- The keyed policies run under the demo key the other targets use, imported
  into PSA by `Bdd/Targets/Common/BddTargetSecurityPolicy_Zephyr.c`. PSA
  cannot withhold a key it holds, so `set key withheld` has the key destroyed
  and `set key available` has it imported again, which PSA gives the same id.
  Both happen on the service thread, ahead of the pack's policy.
- Zephyr starts the PSA provider on the main thread's stack, which the
  target's settings raise for it.
- The machine has no disk. The target's is `solidsyslog-disk.img` in QEMU's
  working directory, read and written by semihosting, so a store laid down by
  one run of the target is there for the next. Zephyr formats it at the first
  mount, and the harness removes it around each scenario.
- The console is polled a byte at a time, as the other QEMU targets' are.
- A run ends through semihosting, which `CONFIG_SEMIHOST` builds in and QEMU
  turns into its own exit status. A fatal error Zephyr raises is written to
  the console as `[board] fault:` and ends the run with status 3.

## Running it

```bash
docker compose -f ci/docker-compose.bdd.yml \
  up --abort-on-container-exit --exit-code-from behave-zephyr \
  behave-zephyr syslog-ng-zephyr
```

The run ends with Behave's summary of the scenarios passed, failed and
skipped.
