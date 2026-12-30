# Zephyr BDD target

The BDD target for Zephyr: the pipeline the other RTOS targets share, in
`Bdd/Targets/Common/`, over the Zephyr pack. It sends over UDP, TCP, TLS and
mutual TLS, addresses the collector by name, and takes its time from Zephyr's realtime
clock, which the harness sets. Its store is in files, through the pack's file
class, or directly on a flash partition, through the pack's NOR flash,
whichever the store's path names. Either is sealed or encrypted through the
pack's PSA Crypto policies where a scenario asks. Its TLS sender registers the test credentials with
Zephyr and draws a new stream from the pack when the harness changes a TLS
setting. The harness leaves out the scenarios tagged `@cipher`, which the
pack's stream does not offer. It is built with user mode, and runs
[an isolated caller](#the-isolated-caller) that logs through the pack's
channel.

The `build-zephyr` CI lane builds it and `bdd-zephyr-syslogng` runs it under
QEMU against its own syslog-ng oracle. `bdd-zephyr-norflash-syslogng` runs the
same image through the store's scenarios again, with the store on the flash.
`bdd-zephyr-syslogng-dualstack` runs a second image, built with IPv4 and IPv6,
through the transport scenarios and those tagged `@ipv6`, and
`bdd-zephyr-syslogng-ipv6only` a third, built with IPv6 alone, through the
`@ipv6` scenarios that need one family. `build-nucleo-zephyr` builds it for
ST's NUCLEO-F767ZI, where it is run by hand.
[`docs/builds.md`](../../../docs/builds.md#zephyr---west-build) has the build
commands.

## A Zephyr application

Unlike the other targets under `Bdd/Targets/`, this one is not reached from
the repository's root `CMakeLists.txt`. It is a Zephyr application: Zephyr's
build system configures it, and supplies the toolchain, the kernel, the
network stack and the board. Nothing here names a compiler flag for the core,
a linker script or a driver source.

| File | What it is |
|---|---|
| `CMakeLists.txt` | Names this repository as a Zephyr module, finds Zephyr through `ZEPHYR_BASE` and adds the pipeline's sources and this directory's to the `app` target Zephyr defines. It chooses the files that differ by board, writes the addresses of a board that is given them when it is built, the harness's mirror of the message size, and the record of what the build compiled against |
| `prj.conf` | The Kconfig settings for every board: which parts of Zephyr are built in, such as networking and sockets, and the library with the tunables set for it |
| `boards/<board>.conf` | The settings for one board, merged over `prj.conf` when that board is built. Zephyr finds the file by the board's name |
| `boards/<board>.overlay` | What the target changes in Zephyr's devicetree for one board, found the same way |
| `boards/mps2_an385-dualstack.conf` | What the emulated board adds to reach a collector over IPv6 as well as IPv4. Zephyr does not find it by name: a build that wants it names it in `EXTRA_CONF_FILE` |
| `boards/mps2_an385-ipv6only.conf` | What takes IPv4 out of that build, named in `EXTRA_CONF_FILE` after the dual-stack file |
| `NetworkedBoard.cmake`, `boards/nucleo_f767zi-network.conf` | What this application and the [Kconfig-wired logger](../ZephyrLogger/README.md) both need on a board cabled to a real network: its addresses and the collector's, the settings for the board's network, clock and debug port, and the banner. The board's own `.conf` holds what only this application needs |
| `main.c` | The sender over the Zephyr pack, and the pack's hostname callback |
| `BddTargetBoard.c` | The pipeline's board seam over Zephyr: the console, written by polling and received under interrupt, and Zephyr's fatal error handler |
| `BddTargetIsolatedCaller_UserMode.c` | The isolated caller: a thread in user mode, its memory domain, and the pack's channel it logs through |
| `BddTargetIsolatedCaller_NoUserMode.c` | The same command in a build without user mode, where the channel calls the logger directly and nothing is isolated |
| `BddTargetBoardRun_Semihosting.c` | The end of a run under an emulator, through semihosting |
| `BddTargetBoardRun_NativeSim.c` | The end of a run on `native_sim`, through the simulator's own exit. Only the Kconfig-wired application is built for that board |
| `BddTargetBoardRun_Console.c` | A run on a board with only its console: a banner at the start, and an exit line and a halt at the end |
| `BddTargetBoardClock_System.c` | The board seam's clock: Zephyr's realtime clock, set by `set time` and read through the pack's clock callback |
| `BddTargetBoardClock_Rtc.c` | The same on a board with a real-time clock, which keeps the time through a reset |
| `BddTargetLink.c` | A console line for each change of the network link |
| `BddTargetCollectorWarmUp.c` | On a board cabled to a real network, finds the way to the collector before the prompt |
| `BddTargetStore.c` | The pipeline's store seam: the store's block device, directly on a flash partition where the store's path is under `/raw` and in files anywhere else |
| `BddTargetFileStore_Disk.c` | Where the files are under an emulator: LittleFS mounted at `/lfs` over the disk, and the pack's file class |
| `BddTargetFileStore_Media.c` | Where the files are on a board with media of its own: FAT on a card or LittleFS on a flash part, by the path the store is given |
| `BddTargetNorFlashPart.c` | The flash a store with no filesystem is on: the pack's NOR flash over the partition the board's overlay labels `bdd_store_blocks`, all of which is the store's |
| `BddTargetDisk.c` | The disk on a machine with none: a file on the host, behind Zephyr's disk-access API |
| `Stdio.c` | The C library's standard streams, joined to the console a line at a time |
| `Stdio_NativeSim.c` | On `native_sim`, where the C library is the host's: standard input read from the console, so that waiting for a line does not stop the simulator |

The pipeline's OS seam for Zephyr is `Bdd/Targets/Common/BddTargetOsPrimitives_Zephyr.c`,
beside the other kernels' implementations.

The board is named when building, with `west build -b mps2/an385`, and what
hardware it has comes from the devicetree Zephyr ships for it. The console's
UART and the Ethernet controller are found there and not in this directory.

Where two boards need different code, each has a whole file and
`CMakeLists.txt` adds one of them, by what the board's settings build in:
`CONFIG_SEMIHOST` for how a run ends and where the store's files are, and
`CONFIG_RTC` for the clock. `CONFIG_USERSPACE` chooses the isolated caller's
file the same way. No source file tests which board it is built for.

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
- The image built with `boards/mps2_an385-dualstack.conf` has IPv6 beside
  IPv4, with the static address `fec0::15` on the prefix QEMU's user-mode
  network gives a guest. Zephyr takes a second address from that prefix by
  itself, as the network advertises it, so the settings give the interface
  room for three. The harness names the collector to it by address in
  the scenarios tagged `@ipv6`, where `fec0::2` is the collector over IPv6,
  and by name in the others.
- Zephyr's driver for the LAN9118 does not receive a full-size frame on this
  machine: it reads two bytes more than the stack's buffer holds, discards
  the frame, and receives nothing after it. QEMU's user-mode network sends
  one only over IPv6, in a TCP segment of 1440 bytes, so the dual-stack
  settings hold the TCP receive window below that. A TLS handshake over IPv6
  times out without it. The settings file says so beside the line.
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
- The machine has no flash either. The overlay gives it one through Zephyr's
  semihosting flash driver, which keeps it in `solidsyslog-flash.img` beside
  the disk, and the harness removes that with the disk. `set store-path
  /raw/STORE` before `set store file` puts the store on it, with no
  filesystem: the runner of the flash lane names that path in
  `BDD_TARGET_STORE_PATH`. The driver writes what it is given over what the
  file held, where a flash part can only clear bits, so this lane does not
  show that a byte can be programmed twice. The run on the board does.
- A run ends through semihosting, which `CONFIG_SEMIHOST` builds in and QEMU
  turns into its own exit status. A fatal error Zephyr raises is written to
  the console as `[board] fault:` and ends the run with status 3, unless the
  thread at fault is the isolated caller.

## The isolated caller

`prj.conf` turns on `CONFIG_USERSPACE` for every board. The pipeline's threads
stay in supervisor mode, so the scenarios the target ran before run as they
did. `set isolated <request>` at the prompt runs one more thread, from start
to finish, in user mode:

| Request | The thread |
|---|---|
| `send` | logs the current message with `SolidSyslogChannel_Log` |
| `send-custom` | logs it with a structured-data element of its own, `caller@32473` |
| `bad-memory` | submits a request whose MSG is memory it cannot read |

- The channel is created for the thread in supervisor mode and destroyed when
  the thread has ended, with `IsolatedCaller` as its APP-NAME and `caller-1`
  as its PROCID.
- The thread's memory domain holds the pack's channel partition, a partition
  with the copy of the message it logs, and Zephyr's C library partition.
  The logger and the rest of the target are outside it.
- The answer is `[isolated] returned`, or `[isolated] ended by the kernel:`
  and Zephyr's reason. The target's fatal error handler returns for this
  thread and no other, so Zephyr ends the thread and the run continues.
- `CONFIG_PRIVILEGED_STACK_SIZE` is raised to hold the record the logger makes
  on the thread's privileged stack.
- The scenarios are those tagged `@isolated_caller`. `behave-zephyr` selects
  them under QEMU, and the board's run script selects them for this image.

Building with `-DCONFIG_USERSPACE=n` after `--` gives the same target with no
user mode. `set isolated send` then logs through a channel on the interactive
thread, and the other requests are refused. `build-zephyr` builds it that way
as well, and does not run it.

## On the NUCLEO-F767ZI

The same application, built with `west build -b nucleo_f767zi`. Zephyr's own
drivers reach the board's console, Ethernet MAC and PHY, real-time clock,
hardware random number generator and the card and flash on its SPI bus, so
none of the board's code under
[`Bdd/Targets/Boards/NucleoF767zi/`](../Boards/NucleoF767zi/README.md) is in
the image. That page has the board's run script and its target checklist.

- The build takes the board's addresses in the variables the board's other
  images take, after `--` on the `west build` line, and defaults them to the
  same documentation addresses. `SOLIDSYSLOG_BDD_BOARD_MAC` is not read:
  Zephyr's driver makes a locally administered hardware address from the
  part's unique id.
- The network has no DNS server, so the collector is addressed by the address
  the build was given.
- The target sends `zephyr-bdd-target` as its HOSTNAME, as it does under QEMU,
  where the board's other images send their address.
- A run starts with the banner the board's other images show, naming the image
  as `ZEPHYR`. It is shown before Zephyr configures the network.
- Zephyr holds `main()` back until the link is up, for five seconds at most.
  The target then opens a TCP connection to the collector and closes it, to
  have the collector's hardware address before the prompt. While the
  collector does not answer it tries again, and gives up at the first attempt
  that fails more than five seconds in. The prompt follows either way. Zephyr
  asks once for the address of a datagram's next hop and drops the datagram
  if no answer comes, and a run sends as soon as it has a prompt.
- Zephyr cuts the debug port while the part sleeps, and sleeps whenever it is
  idle. `CONFIG_STM32_ENABLE_DEBUG_SLEEP_STOP` keeps the port, so that the
  probe can reset the board.
- Each change of the link is a console line, `[board] link up` or
  `[board] link down`.
- `set time` sets the board's real-time clock, through Zephyr's driver for it,
  and Zephyr's realtime clock with it. After a reset the target sets the
  realtime clock from the real-time clock, if that has been set since the
  board was powered. The overlay runs the real-time clock from the board's
  32.768 kHz crystal.
- The store's media are the board's MicroSD card, under FAT at `/SD:`, and
  its W25Q128 flash, under LittleFS at `/lfs`. The overlay describes both to
  Zephyr's drivers and gives LittleFS the first 8 MiB of the flash, the store
  with no filesystem the next 4 MiB, and the Kconfig-wired logger's key 64 KiB
  after that. The pack's
  file class reaches either through Zephyr's filesystem interface.
- The store is on the card unless `set store-path` names another path before
  `set store file`: `set store-path /lfs/STORE` puts it on the flash. Only the
  medium chosen is mounted, and Zephyr formats one that holds no filesystem.
  The card is started first whichever is chosen, so that it is off the bus
  the flash shares.
- `set store-path /raw/STORE` puts the store directly on the flash, with no
  filesystem, in the 4 MiB the overlay leaves after the files' 8 MiB. A block
  of the store is then one 4 KiB sector, which is the page size the board's
  settings give Zephyr's driver.
- `set store wipe` removes every file at the top of the chosen medium, or
  disposes of every block of a store that is directly on the flash.
- The card and the flash run at 6.75 MHz. A card is started at 400 kHz or
  less, and Zephyr's SPI driver cannot divide the bus's clock that far from
  the 108 MHz Zephyr's description of the board gives it, so the overlay
  halves that clock. It also pulls the card's data line up.
- On the flash the store kept up with two messages a second and not with
  four. [Issue 1378](https://github.com/cososo-ltd/solid-syslog/issues/1378)
  has what happened at four. On the card it kept up with twenty a second,
  which is the pace of the image's file-store run, so a run on the flash
  gives its own with `-FileStoreInterval`.
- A run ends with `exit: ok`, or `exit: failed` and its status with the red
  LED lit, and the part halts until it is reset. A fatal error Zephyr raises
  is a `[board] fault:` line first.
- TLS and mutual TLS reach the collector at its address, and check its
  certificate against the name `syslog-ng`. PSA draws its randomness from
  Zephyr's driver for the board's generator.

## Running it

```bash
docker compose -f ci/docker-compose.bdd.yml \
  up --abort-on-container-exit --exit-code-from behave-zephyr \
  behave-zephyr syslog-ng-zephyr
```

The run ends with Behave's summary of the scenarios passed, failed and
skipped. Naming `behave-zephyr-norflash` in place of `behave-zephyr`, in both
places, runs the store's scenarios with the store on the flash.

The dual-stack image has a pair of its own, `behave-zephyr-dualstack` and
`syslog-ng-zephyr-dualstack`, on a network that carries IPv6. They run the
image [built with the dual-stack settings](../../../docs/builds.md#zephyr---west-build),
from `build/zephyr-mps2-an385-dualstack`. Naming `behave-zephyr-ipv6only` in
place of `behave-zephyr-dualstack` runs the image built with IPv6 alone, from
`build/zephyr-mps2-an385-ipv6only`, beside the same collector.
