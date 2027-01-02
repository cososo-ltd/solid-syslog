# Changelog

## [1.0.0](https://github.com/cososo-ltd/solid-syslog/compare/v0.7.0...v1.0.0) (2027-01-02)


### ⚠ BREAKING CHANGES

* S56.01 the logger's error source has a name of its own ([#1511](https://github.com/cososo-ltd/solid-syslog/issues/1511))

### Bug Fixes

* S56.01 the logger's error source has a name of its own ([#1511](https://github.com/cososo-ltd/solid-syslog/issues/1511)) ([a19bc83](https://github.com/cososo-ltd/solid-syslog/commit/a19bc83a47a57f2a5e49d4efb3c7fee7c2365a11))

## [0.7.0](https://github.com/cososo-ltd/solid-syslog/compare/v0.6.0...v0.7.0) (2027-01-01)

The 0.7.0 release reaches a collector on an IPv6 network. The POSIX, Windows, lwIP
Raw, lwIP Sockets and Zephyr packs send over UDP, TCP and TLS to a collector of either
address family, named by its address or by a host name; the
[platform index](https://github.com/cososo-ltd/solid-syslog/blob/v0.7.0/docs/platforms/index.md)
links each pack's page, which says how its addresses are chosen. On lwIP Sockets that
is a dual-stack resolver and datagram beside the IPv4 pair. Over TCP and TLS a
collector that does not answer at one of its addresses is tried at its next.
FreeRTOS-Plus-TCP and VxWorks 6.4 stay IPv4. No platform is added.

Still 0.x: the label describes platform breadth and the absence of field
integrations, not the maturity of the code. Two changes break source compatibility,
each only for code that supplies a Resolver or a Stream of its own; they are under
*Before you upgrade*.

### Before you upgrade

These break source compatibility with 0.6.0, each only for code that supplies the role
itself. Code that wires the library's own classes builds unchanged.

- **A Resolver of your own takes a new parameter.** `Resolve` has
  `enum SolidSyslogAddressChoice choice` before `result`, from the new
  `SolidSyslogAddressChoice.h`. A resolver with one address to give ignores it. Code
  that calls `SolidSyslogResolver_Resolve` itself passes
  `SOLIDSYSLOG_ADDRESS_CHOICE_FIRST` for what 0.6.0 gave. A resolver keeps nothing
  between calls.
- **A Stream of your own fills a new member.** `struct SolidSyslogStream` has
  `OpenAbandoned` directly after `Open`, and it is required: the OpenSSL, Mbed TLS and
  wolfSSL streams call it on their transport when their own `Open` fails after the
  transport opened. A positional initialiser no longer builds; a designated one
  builds and leaves the member NULL. A stream that reports no failed `Open` fills it
  with a function that does nothing, and one carried on another stream passes the
  call on.

These build unchanged but behave differently:

- **On POSIX and Windows a name is looked up in either address family**, where 0.6.0
  asked for IPv4 alone, and the first answer is used first. Where the system gives `localhost` an address in each,
  `::1` is commonly first: a relay listening on `127.0.0.1` alone then receives
  nothing sent to that name over UDP, and over TCP or TLS is reached only after a
  first connection that fails and is reported. Name it by its address for what 0.6.0
  did.
- **A stream sender tries a host's next address after a failed open**, and reconnects
  first to the address that last opened. 0.6.0 used the first address alone, as UDP
  still does.
- **The POSIX, Windows and Zephyr datagrams take their socket at the first send, not
  at `Open`.** A socket the system will not give is a failed send, tried again on the
  next. Until the socket is connected `MaxPayload` answers zero, so a send that fails
  before then keeps its record whole where 0.6.0 could trim it. A Datagram of your
  own: the contract now asks for the same.
- **A Stream of your own reports a failed `Open` once for each detail in a run**, a
  run being every failed `Open` until one succeeds. 0.6.0's contract reported again
  whenever the detail changed, which with two addresses that fail differently is
  every attempt.
- **lwIP Raw and Zephyr accept an IPv6 address**, where 0.6.0 refused one. The lwIP
  Raw numeric resolver now runs under the marshal hop. On Zephyr `CONFIG_SOLIDSYSLOG_ZEPHYR_ADDRESS` depends on
  `NET_IPV4 || NET_IPV6`, and the datagram's stated payload limit applies to an IPv4
  destination alone.

No floor is raised.

One correction to the documentation: the lwIP pages said a record above the payload
limit is trimmed when a send is refused for size. It is trimmed when a send fails for
any reason, as it was in 0.6.0.

### RFC compliance at this release

| RFC | Total | Supported | Partial | Not Met | N/A |
|---|---|---|---|---|---|
| RFC 5424 | 40 | 33 | 0 | 0 | 7 |
| RFC 5425 | 21 | 16 | 0 | 0 | 5 |
| RFC 5426 | 16 | 7 | 0 | 0 | 9 |
| RFC 6587 | 8 | 7 | 0 | 0 | 1 |

No clause changed status since 0.6.0, and no row was added or removed.

The maintainer's assessment, not a certification; each status assumes a conforming
platform supplying the roles it needs. The full matrix:
[`docs/rfc-compliance.md` at `v0.7.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.7.0/docs/rfc-compliance.md).

### Known limitations

No defect in the library is tracked at this release.

The VxWorks 6.4 target checklist was not run for this release, its toolchain being
unavailable. It last ran with the resolver's new parameter in place. The two fixes
that followed, which change how that pack's TCP stream reports a failed `Open`, are
built and unit-tested on the host and have not been built for the target.

### Verifying this release

Six assets are attached: the CycloneDX SBOM, the content-tree SHA-256 and the offline
documentation bundle, each with a cosign signature bundle. Signing is keyless via
GitHub OIDC; there is no personal key. The bundle carries the test report and
coverage of the tagged commit. Commands:
[`docs/security/release-verification.md` at `v0.7.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.7.0/docs/security/release-verification.md).

### ⚠ BREAKING CHANGES

* a connect that fails at one address is reported once when the TLS stream fails at another ([#1500](https://github.com/cososo-ltd/solid-syslog/issues/1500))
* S55.07 a stream sender tries a collector's next address after one fails ([#1493](https://github.com/cososo-ltd/solid-syslog/issues/1493))

### Features

* S55.01 a Linux device sends to a collector on an IPv6 network ([#1471](https://github.com/cososo-ltd/solid-syslog/issues/1471)) ([b67610b](https://github.com/cososo-ltd/solid-syslog/commit/b67610b7cdcafa1ffa06bba030fd9cc2d617973a))
* S55.02 a Windows device sends to a collector on an IPv6 network ([#1474](https://github.com/cososo-ltd/solid-syslog/issues/1474)) ([443507e](https://github.com/cososo-ltd/solid-syslog/commit/443507e445396ceed34c7dc3d34864d27eb0ab49))
* S55.03 an lwIP Raw device sends to a collector on an IPv6 network ([#1480](https://github.com/cososo-ltd/solid-syslog/issues/1480)) ([3dab912](https://github.com/cososo-ltd/solid-syslog/commit/3dab912beeb21907c514847d6d9984aacdb95014))
* S55.04 an lwIP Sockets device sends to a collector on an IPv6 network ([#1475](https://github.com/cososo-ltd/solid-syslog/issues/1475)) ([88d5f77](https://github.com/cososo-ltd/solid-syslog/commit/88d5f77c53d08b78b1aadec388cdd77604d77fc2))
* S55.05 a Zephyr device sends to an IPv6 collector ([#1481](https://github.com/cososo-ltd/solid-syslog/issues/1481)) ([b5c6970](https://github.com/cososo-ltd/solid-syslog/commit/b5c69702afafcc00ccf523e90f98d2d89aa918df))
* S55.06 the POSIX resolver and datagram reach a collector of either family ([#1479](https://github.com/cososo-ltd/solid-syslog/issues/1479)) ([6791704](https://github.com/cososo-ltd/solid-syslog/commit/6791704075b5a92c121698b82607279198ff1b2d))
* S55.07 a stream sender tries a collector's next address after one fails ([#1493](https://github.com/cososo-ltd/solid-syslog/issues/1493)) ([7621ed7](https://github.com/cososo-ltd/solid-syslog/commit/7621ed7d3e4c1f1d3da0e94c30ef9a14acbc5f99))
* S55.08 the NUCLEO-F767ZI's lwIP images send to an IPv6 collector, and its checklist runs them ([#1497](https://github.com/cososo-ltd/solid-syslog/issues/1497)) ([85fc534](https://github.com/cososo-ltd/solid-syslog/commit/85fc534e894a901e09e966116590d72ae8f65f48))


### Bug Fixes

* a collector that fails differently at each address is reported once for each failure ([#1499](https://github.com/cososo-ltd/solid-syslog/issues/1499)) ([aa77112](https://github.com/cososo-ltd/solid-syslog/commit/aa77112b4475036d3fc2dc69eb9a413aa18d7a13))
* a connect that fails at one address is reported once when the TLS stream fails at another ([#1500](https://github.com/cososo-ltd/solid-syslog/issues/1500)) ([e69c2a6](https://github.com/cososo-ltd/solid-syslog/commit/e69c2a6ffd491f330a0c27e1a78b605a8555ae2a))
* a send that fails before a datagram has a path is not read as oversize ([#1490](https://github.com/cososo-ltd/solid-syslog/issues/1490)) ([497b36a](https://github.com/cososo-ltd/solid-syslog/commit/497b36a92f66e3f78ae3a5b80be4000181ed1823))

## [0.6.0](https://github.com/cososo-ltd/solid-syslog/compare/v0.5.0...v0.6.0) (2026-12-27)

The 0.6.0 release adds
[Zephyr](https://github.com/cososo-ltd/solid-syslog/blob/v0.6.0/docs/platforms/zephyr/index.md).
SolidSyslog builds as a Zephyr module configured from Kconfig, on Zephyr 4.4 or later.
It sends over UDP, TCP, TLS and mutual TLS, keeps its store in a file or directly on a
flash partition, sealed or encrypted through PSA Crypto, and takes records from code in
user mode. An application can take its whole logger from `prj.conf`, and
[`solid-syslog-example-zephyr`](https://github.com/cososo-ltd/solid-syslog-example-zephyr/tree/release/0.6.0)
adds it to a networked application one commit at a time. The pack runs on `native_sim`
and under QEMU in CI, and has been
[run by hand on a NUCLEO-F767ZI](https://github.com/cososo-ltd/solid-syslog/blob/v0.6.0/docs/bdd.md#what-has-been-run-on-hardware),
TLS and mutual TLS included.

On Linux, a process that does not hold the logger now
[logs through the process that does](https://github.com/cososo-ltd/solid-syslog/blob/v0.6.0/docs/roles/index.md#isolated-callers),
over a Unix-domain socket. A logger can be created, and logged to, before its store is
ready.

Still 0.x: the label describes platform breadth and the absence of field
integrations, not the maturity of the code. One change breaks source compatibility,
and only for a logger wired over the POSIX message-queue buffer; it is under
*Before you upgrade*.

1.0.0 follows on 22 January 2027, later than the 31 December first given. No features
and no platform packs are planned before it. The time goes on further testing and
review of what this release contains, and on hearing from anyone integrating it: if
something in the public API gets in your way,
[Discussions](https://github.com/cososo-ltd/solid-syslog/discussions) is the place to
say so before 1.0.0 commits to it.

### Before you upgrade

This breaks source compatibility with 0.5.0:

- **`SolidSyslogPosixMessageQueueBuffer` is removed**, with its error codes and the
  tunable `SOLIDSYSLOG_POSIX_MESSAGE_QUEUE_BUFFER_POOL_SIZE`. Use
  `SolidSyslogCircularBuffer` with `SolidSyslogPosixMutex`.

These build unchanged but behave differently:

- **`SolidSyslogBlockStore` opens its device at its first use, not at Create.** First
  use is the first write, read or has-unsent, which is normally the first
  `SolidSyslog_Service` pass. A volume has to be mounted before then, where 0.5.0
  needed it before Create, and a device that cannot be opened is reported then.
  Until first use `GetUsedBytes` answers 0. A resumed store already at or above its
  threshold raises the threshold callback at first use, on whichever task makes it,
  where 0.5.0 raised it inside Create.
- **`SolidSyslogConfig` has two new fields at its end:** `IsStoreReady` and
  `StoreReadyContext`. Zero keeps what 0.5.0 did; a positional initialiser needs
  them.
- **A Stream of your own has two things to check.** The contract now states that
  `Send` is bounded: it fails at once, or waits for room no longer than a bound the
  stream's header states. It also states that a read of no bytes returns 0 and leaves
  the connection open. The POSIX, Winsock, lwIP Sockets and VxWorks 6.4 TCP streams
  were fixed to do the second in this release.

No floor is raised. The Zephyr pack's floor, Zephyr 4.4, is stated for the first time.

### RFC compliance at this release

| RFC | Total | Supported | Partial | Not Met | N/A |
|---|---|---|---|---|---|
| RFC 5424 | 40 | 33 | 0 | 0 | 7 |
| RFC 5425 | 21 | 16 | 0 | 0 | 5 |
| RFC 5426 | 16 | 7 | 0 | 0 | 9 |
| RFC 6587 | 8 | 7 | 0 | 0 | 1 |

No clause changed status since 0.5.0, and no row was added or removed.

The maintainer's assessment, not a certification; each status assumes a conforming
platform supplying the roles it needs. The full matrix:
[`docs/rfc-compliance.md` at `v0.6.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.6.0/docs/rfc-compliance.md).

### Known limitations

No defect in the library is tracked at this release.

### Verifying this release

Six assets are attached: the CycloneDX SBOM, the content-tree SHA-256 and the offline
documentation bundle, each with a cosign signature bundle. Signing is keyless via
GitHub OIDC; there is no personal key. The bundle carries the test report and
coverage of the tagged commit. Commands:
[`docs/security/release-verification.md` at `v0.6.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.6.0/docs/security/release-verification.md).

### ⚠ BREAKING CHANGES

* SolidSyslogPosixMessageQueueBuffer, its error codes and SOLIDSYSLOG_POSIX_MESSAGE_QUEUE_BUFFER_POOL_SIZE are removed. Use SolidSyslogCircularBuffer with SolidSyslogPosixMutex.

### Features

* a logger takes records before its store is ready ([#1409](https://github.com/cososo-ltd/solid-syslog/issues/1409)) ([fd1aaa0](https://github.com/cososo-ltd/solid-syslog/commit/fd1aaa0672b55003f137158b845465470c74ed7e))
* a Zephyr application sends over UDP, TCP, TLS and mutual TLS, with TLS as a socket type and the collector authorised by certificate or pinned fingerprint ([#1372](https://github.com/cososo-ltd/solid-syslog/issues/1372)) ([1677c3a](https://github.com/cososo-ltd/solid-syslog/commit/1677c3a3a3a1fea5015a4e5539e85d0a2f5ce960))
* a Zephyr application takes its whole logger from prj.conf: transport, store, its own version and structured data, and SolidSyslog's faults in Zephyr's log ([#1407](https://github.com/cososo-ltd/solid-syslog/issues/1407)) ([a87a76b](https://github.com/cososo-ltd/solid-syslog/commit/a87a76bb0085f23174e9275cfa3d0ff939d8724f))
* a Zephyr store keeps its records in a file or directly on a flash map partition, sealed or encrypted through PSA Crypto ([#1381](https://github.com/cososo-ltd/solid-syslog/issues/1381)) ([0e9937c](https://github.com/cososo-ltd/solid-syslog/commit/0e9937ca3c9e83d4ea9cd44e850eca90a76e88cb))
* code in Zephyr user mode logs through the logger ([#1388](https://github.com/cososo-ltd/solid-syslog/issues/1388)) ([a16641b](https://github.com/cososo-ltd/solid-syslog/commit/a16641b050cb84298446c8d4cd24efaadfddfa5f))
* remove the POSIX message-queue buffer ([#1398](https://github.com/cososo-ltd/solid-syslog/issues/1398)) ([d596e92](https://github.com/cososo-ltd/solid-syslog/commit/d596e92b439156e5d0864f29490d8317993b5949))
* S54.01 a Linux process logs through the logger of another, over a Unix-domain socket ([#1399](https://github.com/cososo-ltd/solid-syslog/issues/1399)) ([8e69994](https://github.com/cososo-ltd/solid-syslog/commit/8e699947767524f5d208c8793b4358a4011b3aa4))
* S54.03 requests a Linux process could not send are counted and reported by the logger's process ([#1402](https://github.com/cososo-ltd/solid-syslog/issues/1402)) ([050c508](https://github.com/cososo-ltd/solid-syslog/commit/050c508ef7a700e0fea969ae9035d0d2e2495501))
* SolidSyslog builds as a Zephyr module, configured from Kconfig, on Zephyr 4.4 or later ([#1356](https://github.com/cososo-ltd/solid-syslog/issues/1356)) ([0a07e66](https://github.com/cososo-ltd/solid-syslog/commit/0a07e66192c1906003ff5db2235376a028f90799))
* the Zephyr pack runs on native_sim and under QEMU in CI, and has been run by hand on the NUCLEO-F767ZI ([#1439](https://github.com/cososo-ltd/solid-syslog/issues/1439)) ([65ea1e2](https://github.com/cososo-ltd/solid-syslog/commit/65ea1e2f8780855714520c52953abe960ef4db24))


### Bug Fixes

* a facility or severity above 255 gives the fallback PRIVAL ([#1389](https://github.com/cososo-ltd/solid-syslog/issues/1389)) ([5bc2a23](https://github.com/cososo-ltd/solid-syslog/commit/5bc2a2370303c6874391ba7be6acda5125b84f17))
* a read of no bytes keeps the connection on the POSIX, Winsock, lwIP Sockets and VxWorks 6.4 TCP streams ([#1387](https://github.com/cososo-ltd/solid-syslog/issues/1387)) ([9a7ff84](https://github.com/cososo-ltd/solid-syslog/commit/9a7ff849ba2ff7d3b595c1e0f04c23686986f3bc))

## [0.5.0](https://github.com/cososo-ltd/solid-syslog/compare/v0.4.0...v0.5.0) (2026-11-28)

The 0.5.0 release lets the block store keep its blocks
[directly on NOR flash](https://github.com/cososo-ltd/solid-syslog/blob/v0.5.0/docs/roles/flash-store-costs.md),
with no filesystem beneath it, and adds an
[SPI NOR flash pack](https://github.com/cososo-ltd/solid-syslog/blob/v0.5.0/docs/platforms/spinorflash/index.md)
that fills the flash seam from the part's SFDP table. The logger asks the device
[whether capture is on](https://github.com/cososo-ltd/solid-syslog/blob/v0.5.0/docs/cra.md),
which is the user opt-out the Cyber Resilience Act asks for, and holds records in RAM
until the device knows. It also holds delivery back until the device says it knows
where its collector is. The FreeRTOS and CMSIS-RTOS2 BDD targets have been
[run by hand on a NUCLEO-F767ZI](https://github.com/cososo-ltd/solid-syslog/blob/v0.5.0/docs/bdd.md#what-has-been-run-on-hardware),
a Cortex-M7 board, over UDP and TCP, storing to a MicroSD card, to LittleFS on NOR
flash and to NOR flash directly; TLS has not been run there yet. Every CI run records
the compiler and upstream versions each pack was built against, and each pack's page
is held to that record. Coverage is measured by llvm-cov and gated at 99% on lines,
branches and MC/DC.

Still 0.x: the label describes platform breadth and the absence of field
integrations, not the maturity of the code. One change breaks source compatibility,
and only for a block device of your own; it is under *Before you upgrade*.

### Before you upgrade

This breaks source compatibility with 0.4.0:

- **A block device of your own fills `GetBlockCount`.** The `SolidSyslogBlockDevice`
  vtable gains the entry, and `SolidSyslogBlockStore_Create` reads it without a NULL
  check, so a device that leaves it unset crashes there. Answer the number of blocks
  the device has. Fewer than four is refused: `BAD_CONFIG` with the new
  `SOLIDSYSLOG_BLOCK_STORE_ERROR_TOO_FEW_BLOCKS`, and the Null store. `MaxBlocks` now
  clamps to between 2 and that count less 2, where the upper bound was a fixed 98.
  `SolidSyslogFileBlockDevice` answers 100, so a store on it is unchanged.

These build unchanged but behave differently:

- **`SolidSyslogConfig` has four new fields:** `IsDestinationKnown`,
  `DestinationKnownContext`, `GetCaptureState` and `CaptureStateContext`. Zero keeps
  what 0.4.0 did; a positional initialiser needs them.
- **Block store error codes from `SOLIDSYSLOG_BLOCK_STORE_ERROR_THRESHOLD_CROSSED` on
  move up by one**, the new code sitting ahead of them. A handler that matches the
  enumerators is unaffected; one that matches their numbers is not.
- **A block store created over `SolidSyslogNullBlockDevice_Get()` is the Null store**,
  with nothing reported and no pool slot held. In 0.4.0 it was a store that froze as
  it opened the device, and reported that.
- **A LittleFS file is closed and opened again after every write.** It works round
  [LittleFS issue 1247](https://github.com/littlefs-project/littlefs/issues/1247),
  where a file left open could cost an erase for every write. The cost is reads:
  each write ends with LittleFS finding the file by its path again, so a deeper path
  or a fuller directory costs more.

These floors are raised, or stated for the first time:

- **Mbed TLS 3.6.3 or later**, where the page said 3.6. The AES-GCM policy decrypts a
  stored record in place, which the GCM API permits from that release. An alternative
  implementation under `MBEDTLS_GCM_ALT` must accept the same.
- **FatFs R0.13, lwIP 2.1.0 and the CMSIS-RTOS2 API 2.1.0** are now stated as the
  floors of their packs, each with the reason on its page.

One correction to the documentation is worth acting on:

- **The Mbed TLS wall clock is bound with `MBEDTLS_PLATFORM_TIME_MACRO`.** The page
  gave `MBEDTLS_PLATFORM_TIME_ALT` and `mbedtls_platform_set_time`, which works but
  leaves a newlib build with `nosys.specs` linking the `_gettimeofday` stub, with a
  linker warning.

### RFC compliance at this release

| RFC | Total | Supported | Partial | Not Met | N/A |
|---|---|---|---|---|---|
| RFC 5424 | 40 | 33 | 0 | 0 | 7 |
| RFC 5425 | 21 | 16 | 0 | 0 | 5 |
| RFC 5426 | 16 | 7 | 0 | 0 | 9 |
| RFC 6587 | 8 | 7 | 0 | 0 | 1 |

No clause changed status since 0.4.0, and no row was added or removed.

The maintainer's assessment, not a certification; each status assumes a conforming
platform supplying the roles it needs. The full matrix:
[`docs/rfc-compliance.md` at `v0.5.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.5.0/docs/rfc-compliance.md).

### Known limitations

No defect in the library is tracked at this release.

### Verifying this release

Six assets are attached: the CycloneDX SBOM, the content-tree SHA-256 and the offline
documentation bundle, each with a cosign signature bundle. Signing is keyless via
GitHub OIDC; there is no personal key. The bundle carries the test report and
coverage of the tagged commit. Commands:
[`docs/security/release-verification.md` at `v0.5.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.5.0/docs/security/release-verification.md).

### ⚠ BREAKING CHANGES

* S52.01 the block store takes its number of blocks from its device ([#1279](https://github.com/cososo-ltd/solid-syslog/issues/1279))

### Features

* S48.01 every CI run records the compiler and upstream versions each pack was tested against ([#1197](https://github.com/cososo-ltd/solid-syslog/issues/1197)) ([e80ffa0](https://github.com/cososo-ltd/solid-syslog/commit/e80ffa0044732951dfced6621130f6093f76942e))
* S48.03 a rebuilt image reaches solid-syslog as a tested pull request without a hand-edited digest ([#1200](https://github.com/cososo-ltd/solid-syslog/issues/1200)) ([73ab01b](https://github.com/cososo-ltd/solid-syslog/commit/73ab01b6140f80382068bfcf314bb2359c0c8cee))
* S50.01 the NUCLEO-F767ZI is brought up and CI builds its firmware ([#1223](https://github.com/cososo-ltd/solid-syslog/issues/1223)) ([9890920](https://github.com/cososo-ltd/solid-syslog/commit/98909204df14f38de2b2d7d47797b299ba306552))
* S50.03 the lwIP Raw target sends UDP and TCP from the NUCLEO-F767ZI ([#1232](https://github.com/cososo-ltd/solid-syslog/issues/1232)) ([e7197ac](https://github.com/cososo-ltd/solid-syslog/commit/e7197acbd2c6170b5e6750cdfbe7199425a840f8))
* S50.05 the CMSIS-RTOS2 lwIP Sockets target runs on the NUCLEO-F767ZI ([#1261](https://github.com/cososo-ltd/solid-syslog/issues/1261)) ([ba9c728](https://github.com/cososo-ltd/solid-syslog/commit/ba9c728483c77a649b63dc9913e6e32e575d9863))
* S50.06 the FreeRTOS-Plus-TCP target runs on the NUCLEO-F767ZI ([#1263](https://github.com/cososo-ltd/solid-syslog/issues/1263)) ([9ce15ca](https://github.com/cososo-ltd/solid-syslog/commit/9ce15ca4b793c00fe68e775c02e61dd11a6fe157))
* S50.07 the NUCLEO-F767ZI stores to a MicroSD card, and runs the [@store](https://github.com/store) scenarios ([#1258](https://github.com/cososo-ltd/solid-syslog/issues/1258)) ([c53d824](https://github.com/cososo-ltd/solid-syslog/commit/c53d824358589a6e54866fb21fe65c049e2fee3f))
* S50.08 the FreeRTOS-Plus-TCP image on the NUCLEO-F767ZI stores to the MicroSD card, and runs the [@store](https://github.com/store) scenarios ([#1265](https://github.com/cososo-ltd/solid-syslog/issues/1265)) ([690341d](https://github.com/cososo-ltd/solid-syslog/commit/690341da6ce91f49b8a222ea71e144e7c539941e))
* S50.09 the CMSIS-RTOS2 image on the NUCLEO-F767ZI stores to LittleFS on the W25Q128, and runs the [@store](https://github.com/store) scenarios ([#1267](https://github.com/cososo-ltd/solid-syslog/issues/1267)) ([c114327](https://github.com/cososo-ltd/solid-syslog/commit/c1143277e7fcf4ade9d388556b99ae3611eb2d2e))
* S50.11 the NUCLEO-F767ZI runs with its caches on ([#1250](https://github.com/cososo-ltd/solid-syslog/issues/1250)) ([a56a0ae](https://github.com/cososo-ltd/solid-syslog/commit/a56a0ae05009118a1afb52eb8390b1cf1229ca00))
* S50.12 the NUCLEO-F767ZI is given the time, and runs the [@rtc](https://github.com/rtc) scenarios ([#1253](https://github.com/cososo-ltd/solid-syslog/issues/1253)) ([e69dbc0](https://github.com/cososo-ltd/solid-syslog/commit/e69dbc090539f8150b6c63a368bf0439e51da8c1))
* S52.01 the block store takes its number of blocks from its device ([#1279](https://github.com/cososo-ltd/solid-syslog/issues/1279)) ([6c45e4d](https://github.com/cososo-ltd/solid-syslog/commit/6c45e4dc94b0fd6f20d2982fa938f72a1725f96d))
* S52.02 a NUCLEO image keeps its block store directly on NOR flash, measured beside LittleFS ([#1304](https://github.com/cososo-ltd/solid-syslog/issues/1304)) ([d10c329](https://github.com/cososo-ltd/solid-syslog/commit/d10c32929fcf0c52416665906bf38980bb810a00))
* S52.02 an SPI NOR flash pack fills the flash seam from the part's SFDP table ([#1293](https://github.com/cososo-ltd/solid-syslog/issues/1293)) ([e0d67cf](https://github.com/cososo-ltd/solid-syslog/commit/e0d67cfc4c77c3794ec72a33730c042b3b268f6b))
* S52.02 the block store's blocks can be kept directly on NOR flash ([#1287](https://github.com/cososo-ltd/solid-syslog/issues/1287)) ([e6630a0](https://github.com/cososo-ltd/solid-syslog/commit/e6630a03da96bfb0c860a76bccb503fe96198ea1))
* S52.04 the SPI NOR flash pack calls the bus's WhileBusy while it waits for the part ([#1306](https://github.com/cososo-ltd/solid-syslog/issues/1306)) ([5700012](https://github.com/cososo-ltd/solid-syslog/commit/57000127282510a322e050a2d4847d3b3d100562))
* S53.01 the logger asks the device whether capture is on, and holds records in RAM until it knows ([#1282](https://github.com/cososo-ltd/solid-syslog/issues/1282)) ([16ea1f2](https://github.com/cososo-ltd/solid-syslog/commit/16ea1f284d1341220bcd8c881d2ed40a2bdf300f))
* the logger holds delivery back until the device says its destination is known ([#1235](https://github.com/cososo-ltd/solid-syslog/issues/1235)) ([beeed5a](https://github.com/cososo-ltd/solid-syslog/commit/beeed5aa78947214a3c52c44f30b215705332cff))


### Bug Fixes

* a block store over its block ceiling evicts down to it before a rotation takes a block ([#1297](https://github.com/cososo-ltd/solid-syslog/issues/1297)) ([f8a72bf](https://github.com/cososo-ltd/solid-syslog/commit/f8a72bfe3bd26582e59c19ead415c3d54f5768b4))
* a LittleFS file is opened again after every write ([#1294](https://github.com/cososo-ltd/solid-syslog/issues/1294)) ([0c12722](https://github.com/cososo-ltd/solid-syslog/commit/0c12722670e9a5ac9c7fed3d83c07b8d0219caff))
* the contiguity step waits for a report the store drains behind the last client record ([#1185](https://github.com/cososo-ltd/solid-syslog/issues/1185)) ([66226f9](https://github.com/cososo-ltd/solid-syslog/commit/66226f91e42521cae3feea98ea0ff3d9b585204e))

## [0.4.0](https://github.com/cososo-ltd/solid-syslog/compare/v0.3.0...v0.4.0) (2026-11-09)

The 0.4.0 release adds self-reporting. The library writes a
[syslog record about its own failures](https://github.com/cososo-ltd/solid-syslog/blob/v0.4.0/docs/self-reporting.md),
on by default, so a collector learns which audit-processing fault occurred rather
than only that records are missing. It adds wolfSSL as a third TLS pack, with both
at-rest policies, tested on Linux and built from source under QEMU. The block store
is now tested adversarially in CI, with every single media fault applied at every
position. A failed connect or a refused handshake is reported once per outage, not
once per attempt. Every CI run's test results and coverage, gated at 99%, are
published with the documentation.

Still 0.x: the label describes platform breadth and the absence of field
integrations, not the maturity of the code. Two changes break source compatibility,
both under *Before you upgrade*.

### Before you upgrade

These break source compatibility with 0.3.0:

- **FreeRTOS-Plus-TCP V4.3.0 or later.** The Plus-TCP pack uses the names V4.3.0 gave
  the next-hop lookup result. No SolidSyslog header changed; upgrade Plus-TCP.
- **`SOLIDSYSLOG_BLOCK_STORE_ERROR_DISCARD_FAILED` is removed.** A rejected record is
  no longer marked on the device, so the failure cannot arise.

These build unchanged but behave differently:

- **Reports need room.** A report carries one more SD-ELEMENT than the application's
  records, so a `SOLIDSYSLOG_MAX_MESSAGE_SIZE` fitted tightly to those truncates it;
  the hardening path's example grew from 400 to 560 octets. A report also occupies
  store capacity, one per kind per run of the fault, and the table of pending events
  adds sixteen slots of 16 bytes of static RAM on a 32-bit target.
- **`SolidSyslogConfig` has three new fields:** `Scratch`, `IsEventReportingOn` and
  `EventReportingContext`. Zero keeps the defaults; a positional initialiser needs
  them.
- **Two new categories reach a handler:** `SOLIDSYSLOG_CAT_LOGGER_HALTED` and
  `SOLIDSYSLOG_CAT_STORE_THRESHOLD_CROSSED`.
- **A NULL mutex or NULL ring is refused at Create.** `SolidSyslogCircularBuffer_Create`
  and `SolidSyslogPosixMessageQueueBuffer_Create` report `BAD_CONFIG` and return the
  NullBuffer, where 0.3.0 dereferenced the NULL at the first write. A wiring that
  logs and services on one thread passes `SolidSyslogNullMutex_Get()`.

### RFC compliance at this release

| RFC | Total | Supported | Partial | Not Met | N/A |
|---|---|---|---|---|---|
| RFC 5424 | 40 | 33 | 0 | 0 | 7 |
| RFC 5425 | 21 | 16 | 0 | 0 | 5 |
| RFC 5426 | 16 | 7 | 0 | 0 | 9 |
| RFC 6587 | 8 | 7 | 0 | 0 | 1 |

No clause changed status since 0.3.0, and no row was added or removed. The records
the logger writes about itself carry an SD-ID under the maintainer's IANA private
enterprise number, as RFC 5424 section 7.2.2 requires.

The maintainer's assessment, not a certification; each status assumes a conforming
platform supplying the roles it needs. The full matrix:
[`docs/rfc-compliance.md` at `v0.4.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.4.0/docs/rfc-compliance.md).

### Known limitations

No defect is tracked at this release.

### Verifying this release

Six assets are attached: the CycloneDX SBOM, the content-tree SHA-256 and the offline
documentation bundle, each with a cosign signature bundle. Signing is keyless via
GitHub OIDC; there is no personal key. The bundle carries the test report and
coverage of the tagged commit. Commands:
[`docs/security/release-verification.md` at `v0.4.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.4.0/docs/security/release-verification.md).

### ⚠ BREAKING CHANGES

* S47.04 upstream pins move to current releases; Plus-TCP needs V4.3.0 ([#1171](https://github.com/cososo-ltd/solid-syslog/issues/1171))
* S25.02 a rejected record is stepped past unmarked ([#1113](https://github.com/cososo-ltd/solid-syslog/issues/1113))

### Features

* a refused TLS peer's dates are named ahead of its name, on all three packs ([#1140](https://github.com/cososo-ltd/solid-syslog/issues/1140)) ([ac49cf5](https://github.com/cososo-ltd/solid-syslog/commit/ac49cf53949518a7bfbed685b02439ef37b5793a))
* S38.01 injectable log scratch so the message buffer costs RAM once, not once per task ([#1096](https://github.com/cososo-ltd/solid-syslog/issues/1096)) ([a5b766e](https://github.com/cososo-ltd/solid-syslog/commit/a5b766eabec49ca4fd3c363ccd019e509d610ff9))
* S44.02 pending-kind table behind SolidSyslog_Error, capture only ([#1131](https://github.com/cososo-ltd/solid-syslog/issues/1131)) ([3bebe32](https://github.com/cososo-ltd/solid-syslog/commit/3bebe324039f3953f94ec2a2d47d6b02d2f7d21b))
* S44.03 Service reports a buffer loss as a record of its own ([#1137](https://github.com/cososo-ltd/solid-syslog/issues/1137)) ([6897120](https://github.com/cososo-ltd/solid-syslog/commit/6897120ab094628e7eb80bcb45bec90dab6f6c0c))
* S44.04 the full first-cut set of reported kinds, each with its scenario invariant ([#1146](https://github.com/cososo-ltd/solid-syslog/issues/1146)) ([6c3f514](https://github.com/cososo-ltd/solid-syslog/commit/6c3f5149e0fc39f4898a035d6fc991c3c321e4a4))
* S44.05 store threshold crossed and logger halted are raised as events and reported ([#1149](https://github.com/cososo-ltd/solid-syslog/issues/1149)) ([5f32716](https://github.com/cososo-ltd/solid-syslog/commit/5f32716e076f4680f2c4cc5d6158e7b7dfefc849))
* S47.05 a browsable test report of every CI run is published with the documentation ([#1181](https://github.com/cososo-ltd/solid-syslog/issues/1181)) ([2e099f1](https://github.com/cososo-ltd/solid-syslog/commit/2e099f16c8593eda6848a9e7ea4938719d57efb0))
* S47.06 coverage can be inspected line by line on the documentation site ([#1176](https://github.com/cososo-ltd/solid-syslog/issues/1176)) ([a88c0fe](https://github.com/cososo-ltd/solid-syslog/commit/a88c0fea27216f6e634671fdcd519bc4ed7c15dc))
* wolfSSL is supported - the stream and credentials role over Posix TCP, pinned fingerprints, cipher policy and mutual TLS, both at-rest policies, on Linux and built from source on the CMSIS-RTOS2 lwIP Sockets QEMU target ([#1125](https://github.com/cososo-ltd/solid-syslog/issues/1125)) ([430bfc8](https://github.com/cososo-ltd/solid-syslog/commit/430bfc81422c63aa872490a272d28a355410f1b8))


### Bug Fixes

* a reset that lands before Open reads its pcb is a refusal, not a missing endpoint ([#1130](https://github.com/cososo-ltd/solid-syslog/issues/1130)) ([04ba6f3](https://github.com/cososo-ltd/solid-syslog/commit/04ba6f39f640966874b50e240326f18285d919c4))
* a stream reports a failed connect once per outage, not once per attempt ([#1112](https://github.com/cososo-ltd/solid-syslog/issues/1112)) ([5cab846](https://github.com/cososo-ltd/solid-syslog/commit/5cab8465081107630ea2bba44c2a1e7f9919ffc7))
* a TLS credentials source reports a refusal that fails Install once per run, not once per attempt ([#1142](https://github.com/cososo-ltd/solid-syslog/issues/1142)) ([a9a99c9](https://github.com/cososo-ltd/solid-syslog/commit/a9a99c9a18873dd5e57191031a1434c92500619b))
* CircularBuffer and PosixMessageQueueBuffer report a NULL mutex instead of dereferencing it ([#1097](https://github.com/cososo-ltd/solid-syslog/issues/1097)) ([a838a9a](https://github.com/cososo-ltd/solid-syslog/commit/a838a9a0b898454855cc05129da9be1c1d8f5934))
* S25.02 a rejected record is stepped past unmarked ([#1113](https://github.com/cososo-ltd/solid-syslog/issues/1113)) ([34445e2](https://github.com/cososo-ltd/solid-syslog/commit/34445e240c443b2deee78b4db61cb3767302fe16))
* S25.03 a hole in the block set no longer wraps the resume run or evicts an intact block ([#1111](https://github.com/cososo-ltd/solid-syslog/issues/1111)) ([1c63bce](https://github.com/cososo-ltd/solid-syslog/commit/1c63bce49133024772c73f4d6a9883fc2f8970d8))
* S25.05 a block the read has finished with is disposed of however its last record was passed ([#1117](https://github.com/cososo-ltd/solid-syslog/issues/1117)) ([0c41265](https://github.com/cososo-ltd/solid-syslog/commit/0c412652df050d088662c78cca12e2ac5e13d635))
* S47.04 upstream pins move to current releases; Plus-TCP needs V4.3.0 ([#1171](https://github.com/cososo-ltd/solid-syslog/issues/1171)) ([510a6f2](https://github.com/cososo-ltd/solid-syslog/commit/510a6f29cd32d36b0ffdad41482f3f356524340c))
* the circular buffer reports a NULL ring at Create and returns the NullBuffer ([#1102](https://github.com/cososo-ltd/solid-syslog/issues/1102)) ([7ff7e9d](https://github.com/cososo-ltd/solid-syslog/commit/7ff7e9d98ad93e20236d994d2d0b016beaccafad))
* the three TLS streams report a refusal that ends an Open once per run, not once per attempt ([#1141](https://github.com/cososo-ltd/solid-syslog/issues/1141)) ([83aaea3](https://github.com/cososo-ltd/solid-syslog/commit/83aaea36dcbfbec54230ccc247338aee0770dc53))

## [0.3.0](https://github.com/cososo-ltd/solid-syslog/compare/v0.2.0...v0.3.0) (2026-10-31)

The failure-policy release. 0.3.0 lets a device decide what a full queue gives up:
the ring, the store and the logger each ask one function of yours whether to drop
the oldest records, the newest, or halt. Loss is reported once per run, a store whose
device fails stops using it, and a stored record that fails verification is discarded
and the rest delivered. Every error names itself, and a platform's own code travels
in the event. VxWorks 6.4 is added.

Still 0.x: the label describes platform breadth and the absence of field
integrations, not the maturity of the code. This release breaks the public API; every
break is under *Before you upgrade*.

### Before you upgrade

These break source compatibility with 0.2.0.

Wiring the logger:

- **The circular buffer takes a discard policy.** `SolidSyslogCircularBuffer_Create`
  takes two more arguments, a `SolidSyslogDiscardPolicyFunction` and its context.
  `NULL, NULL` builds, but applies Oldest: a full ring now drops its oldest records to
  make room, where 0.2.0 refused the newest. To keep 0.2.0's behaviour, pass a
  function that answers `SOLIDSYSLOG_DISCARD_POLICY_NEWEST`.
- **The block store takes its policy as a function.** In
  `SolidSyslogBlockStoreConfig`, `DiscardPolicy` is replaced by `GetDiscardPolicy`
  and `DiscardPolicyContext`, and `OnStoreFull`, `StoreFullContext` and the
  `SolidSyslogStoreFullCallback` type are removed. `NULL` applies Oldest, as a zeroed
  0.2.0 config did.
- **Halt belongs to the logger.** A store whose policy answers Halt refuses the record
  that does not fit, as under Newest. The logger stops only when its own policy
  answers Halt, set through the new `GetDiscardPolicy` and `DiscardPolicyContext` on
  `SolidSyslogConfig`. Give the logger, the store and the buffer the same function,
  and move an `OnStoreFull` callback to the logger's new `OnHalt` and `HaltContext`.
  A logger left on the default carries on past a full store, and the records the
  store refuses are lost and reported as `SOLIDSYSLOG_CAT_STORE_RECORDS_LOST`. A halt
  no longer latches: the first `SolidSyslog_Service` after the policy stops answering
  Halt resumes, with everything held still in place.
- **`SolidSyslogStore_IsHalted` is removed**, with the Store vtable's `IsHalted` slot.
  `SolidSyslog_Service` returns `SOLIDSYSLOG_SERVICE_HALTED` while the logger is
  halted, and `OnHalt` is called when it halts.
- **Sleep takes a `uint32_t`.** `SolidSyslogSleepFunction`, `SolidSyslogPosix_Sleep`
  and `SolidSyslogWindows_Sleep` take `uint32_t milliseconds` rather than `int`.
  Change the parameter of any sleep function you wrote.
- **A connect deadline is at most five minutes.** A
  `SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS` above `SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS_MAX`
  stops the build, and a `SolidSyslogTcpConnectTimeoutFunction` that answers more is
  held to it.
- **A manifest or IDE build needs the new source list.** 0.3.0 adds Core sources,
  among them the functions that name error codes, which every shipped error source
  refers to, so a project still compiling 0.2.0's list does not link. Regenerate it
  with the `manifest` target. CMake and `solidsyslog.mk` consumers pick the new
  sources up unaided.

Platform packs:

- **Three datagrams take a config.** `SolidSyslogLwipRawDatagram_Create`,
  `SolidSyslogLwipSocketDatagram_Create` and `SolidSyslogPlusTcpDatagram_Create` each
  take a pointer to a config that states the IPv4 payload the path carries, which
  these stacks cannot discover. `NULL` keeps 0.2.0's 480 octets, now the
  `SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT` tunable.
- **The POSIX message-queue buffer takes a mutex and a discard policy, and no
  message size.** `SolidSyslogPosixMessageQueueBuffer_Create` takes a mutex first,
  `maxMessages` as a `size_t` rather than a `long`, and a discard-policy function and
  its context last. `maxMessageSize` is gone: the queue's messages are
  `SOLIDSYSLOG_MAX_MESSAGE_SIZE` bytes. Pass `SolidSyslogPosixMutex_Create()` unless
  one thread both logs and calls `SolidSyslog_Service`. The queue's name is unlinked
  as soon as it is open, so it is reachable by name only for that moment and a crash
  leaves none behind; a queue that already exists under the name is refused,
  reported as ERROR with the errno, where 0.2.0 opened it. `NULL` for the policy applies Oldest: a full queue now gives up
  its oldest record, where 0.2.0 dropped the newest, and a function answering
  `SOLIDSYSLOG_DISCARD_POLICY_NEWEST` keeps 0.2.0's behaviour. A full queue is
  reported as `SOLIDSYSLOG_CAT_BUFFER_RECORDS_LOST` at WARNING, once per run of
  losses, where 0.2.0 raised `SOLIDSYSLOG_CAT_BUFFER_BACKEND_FAILED` at ERROR for
  every refused record.

Error handlers:

- **`SolidSyslogErrorEvent` has two new fields and a new order:** `Severity`,
  `Category`, `HasNativeCode`, `Source`, `Detail`, `NativeCode`. A handler that reads
  the fields by name needs no change; code that builds an event with a positional
  initialiser does.
- **A handler must not call back into SolidSyslog** - not `SolidSyslog_Log`, not
  `SolidSyslog_Service`, nor any Create or Destroy. 0.2.0's documentation did not say
  so. A handler that logs its events through the library has to record them instead,
  and log them from your own code once it has returned.
- **Eight new categories can reach a handler:** `SOLIDSYSLOG_CAT_BUFFER_RECORDS_LOST`,
  `SOLIDSYSLOG_CAT_DATAGRAM_NEXT_HOP_UNRESOLVED`, `SOLIDSYSLOG_CAT_FILE_IO_FAILED`,
  `SOLIDSYSLOG_CAT_SENDER_RECORDS_LOST`, `SOLIDSYSLOG_CAT_STORE_WRITE_FAILED`,
  `SOLIDSYSLOG_CAT_STORE_FROZEN`, `SOLIDSYSLOG_CAT_STORE_RECORD_DISCARDED` and
  `SOLIDSYSLOG_CAT_STORE_RECORDS_LOST`. Check what yours does with a category it does
  not recognise.

Adapters you wrote yourself:

- **Buffer has a new `IsFull` slot, and it is not optional.** `SolidSyslog_Service`
  calls it whenever it holds a record for the sender, so a buffer written for 0.2.0
  that leaves it unset still builds, and calls through a null pointer once a send
  fails with no store. A buffer that never queues answers false.
- **Store:** `Write` returns `enum SolidSyslogStoreWriteResult` rather than `bool`,
  and the `IsHalted` slot is gone.
- **BlockDevice and File:** `Size` returns `bool` and writes the size through a new
  parameter, and `SolidSyslogBlockDevice_Size` and `SolidSyslogFile_Size` change with
  it. Return false when the size cannot be learned: a store takes that as a failed
  device, where 0.2.0's 0 on error read as an empty block.
- **SecurityPolicy:** `OpenRecord` returns `enum SolidSyslogSecurityPolicyOpenResult`
  rather than `bool`. Answer `SOLIDSYSLOG_SECURITY_POLICY_OPEN_REJECTED` for a record
  that fails verification, which the store discards, and
  `SOLIDSYSLOG_SECURITY_POLICY_OPEN_COULD_NOT_RUN` where the key is unavailable or the
  backend fails, which the store keeps and tries again.
- **Datagram and Stream** must refuse `Open` on a transport that is already open:
  return false, keep what is held, and report it. A Datagram over a stack that drops
  what it has accepted while it resolves the next hop confirms the next hop before
  answering SENT, and a Stream's `Send` makes sure the peer has not closed its end
  before taking a record. `SolidSyslogDatagramDefinition.h` and
  `SolidSyslogStreamDefinition.h` state each in full.
- **Error sources** have a `DetailName` field. Set it to your role's
  `SolidSyslog<Role>Errors_Name` so a handler can name your codes, and report a
  platform's own code with `SolidSyslog_ErrorWithNativeCode`.

These build unchanged but behave differently:

- **Mount the store's volume before creating the store.** The block store opens its
  device when it is created, and a failure there freezes it, reported as
  `SOLIDSYSLOG_CAT_STORE_FROZEN` with `SOLIDSYSLOG_BLOCK_STORE_ERROR_OPEN_FAILED`.
  Create the store once the volume is mounted, and the logger after it.
- **A store whose device fails stops using it.** The first failed device operation
  is reported once; delivery continues without storage until the store is created
  again, and what the device held stays on it for the next start.
- **A stored record the policy cannot check is kept.** A keyed policy that cannot get
  its key while reading a record leaves it in the store, with the records behind it,
  and tries again on the next pass. 0.2.0 discarded it.
- **With no store, a refused record is held, not dropped at once.**
  `SolidSyslog_Service` retries it on each pass and returns
  `SOLIDSYSLOG_SERVICE_BLOCKED` meanwhile. Records logged in the meantime wait in the
  buffer, and once it fills the logger's policy decides: under the default, Oldest,
  the held record goes first. A store that has frozen behaves the same way.
- **The record Service works on lives in the logger**, not on the stack of the task
  that calls it. Static RAM grows by `SOLIDSYSLOG_MAX_MESSAGE_SIZE` for each logger in
  the pool - 480 bytes at the defaults - and the service task's stack needs that
  much less.
- **`SolidSyslogSwitchingSender_Create` refuses a NULL element** within `SenderCount`,
  and a `SenderCount` of 0, and returns the NullSender, so nothing is sent through it.
  A selector that answers an index out of range still routes the record to the
  NullSender, and the loss is now reported as `SOLIDSYSLOG_CAT_SENDER_RECORDS_LOST` at
  CRITICAL, once per run, where 0.2.0 said nothing.
- **The UDP sender reports a record it cannot send even trimmed.** One that trims to
  nothing, or is refused for size again once trimmed, is discarded as before, and the
  loss is now reported as `SOLIDSYSLOG_CAT_SENDER_RECORDS_LOST` at ERROR, once per run.
- **On POSIX, a dead peer is detected at the keepalive window.** `TCP_USER_TIMEOUT` is
  set to the idle period plus the interval across every probe, 85 s at the defaults,
  so a silent peer is dropped one window after it last sent anything and an
  unacknowledged write one window after it was sent. 0.2.0 set a fixed 30 s, which on
  Linux also cut keepalive short at about 55 s. To detect sooner, lower the three
  `SOLIDSYSLOG_TCP_KEEPALIVE_*` tunables.
- **`Delete` counts an absent path as removed** on ChaN FatFs, FreeRTOS-Plus-FAT, POSIX
  and Windows, as the File contract has always said. 0.2.0 answered false, which froze
  the store as a media fault at the next eviction or drain.
- **`SolidSyslogBlockStore_Create` refuses a policy whose trailer does not fit.** A
  `SolidSyslogSecurityPolicy` with a `TrailerSize` above `SOLIDSYSLOG_MAX_INTEGRITY_SIZE`,
  and a NULL config or `BlockDevice`, are each reported at CRITICAL under `BAD_CONFIG`
  and Create returns the NullStore. 0.2.0 stored records with the Null policy,
  unprotected and unreported, in the first case.
- **Both TLS streams poll the handshake every 10 ms**, not every millisecond. The
  budget still counts the sleeps requested, so a sleep that rounds up to a coarse tick
  stretches it ten times less.
- **The lwIP Sockets TCP stream compiles only where `LWIP_SOCKET_SELECT` is on.** A
  build with it off keeps the rest of the pack, where 0.2.0 failed to compile it.
- **The OpenSSL stream keeps a stricter TLS setting.** Its security level 2 and
  TLS 1.2 minimum are floors: a higher `@SECLEVEL` in a profile's `CipherList`, or a
  stricter `MinProtocol` or `@SECLEVEL` in the host's `openssl.cnf`, now applies,
  where 0.2.0 lowered it to the floor. A TLS 1.2 collector without secure
  renegotiation is refused even where `openssl.cnf` sets `UnsafeLegacyServerConnect`
  or `UnsafeLegacyRenegotiation`.
  A collector accepted before may now be refused.
- **`MaxBlocks` is clamped to 98**, not 99.
- **A second `Open` on an open transport fails** and is reported at CRITICAL. Only
  code that opens a transport it holds can meet this.
- **On FreeRTOS-Plus-TCP, a datagram to an unresolved next hop waits** up to
  `SOLIDSYSLOG_DATAGRAM_RESOLVE_WAIT_MS`, 100 ms by default, on the task that sends,
  where 0.2.0 yielded once for about 50 ms. A next hop still unresolved fails the
  send and is reported.

Documentation corrected, where the old text would have cost you:

- A CMake host consumer of the OpenSSL pack calls `find_package(OpenSSL 3.0
  REQUIRED)` itself; the documented recipe did not, and does not configure.
- `SolidSyslogMetaSd` without a counter is a fatal `BAD_CONFIG`: no meta element is
  emitted. The docs called it degraded, and said every `sequenceId` would read 1.
- FreeRTOS needs `configUSE_MUTEXES=1` as well as static allocation; without both the
  mutex does not link.
- The POSIX message-queue buffer needs a real mutex whenever `Log` and `Service` run
  on different threads.
- Rotating the Mbed TLS PEM-buffer source means writing the new PEM over the original
  buffer, whose `Length` at Create covers the largest PEM it will hold, with NULs after
  the PEM; re-pointing the config, as documented, changes nothing.
- On every address pack, an address drawn past its pool is a shared fallback, not a
  Null object. One SolidSyslog instance per process is the supported configuration,
  and under it no two senders use the fallback at once.
- A `SolidSyslogSleepFunction` must wait at least the time asked: connect, resolve
  and handshake budgets count the sleeps requested, so a yield spends them at once.
- A stored record is sealed per record, not as a store: removing records, or flipping
  which are marked sent, is not detected on the device.

### RFC compliance at this release

| RFC | Total | Supported | Partial | Not Met | N/A |
|---|---|---|---|---|---|
| RFC 5424 | 40 | 33 | 0 | 0 | 7 |
| RFC 5425 | 21 | 16 | 0 | 0 | 5 |
| RFC 5426 | 16 | 7 | 0 | 0 | 9 |
| RFC 6587 | 8 | 7 | 0 | 0 | 1 |

No clause changed status since 0.2.0, and no row was added or removed. One note
changed: the RFC 5424 section 5 row names the UDP sender's trim of a record the path
will not carry as the one deliberate alteration, permitted by RFC 5426 section 3.1.

The maintainer's assessment, not a certification; each status assumes a conforming
platform supplying the roles it needs. The full matrix:
[`docs/rfc-compliance.md` at `v0.3.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.3.0/docs/rfc-compliance.md).

### Known limitations

Every limitation 0.2.0 shipped with is resolved: the OpenSSL pin-first ordering
([#919](https://github.com/cososo-ltd/solid-syslog/issues/919)), the lwIP Raw
resolver's IPv6 answer ([#842](https://github.com/cososo-ltd/solid-syslog/issues/842))
and the store's unreported verification and write failures
([#921](https://github.com/cososo-ltd/solid-syslog/issues/921)).

The pre-release audit questioned nine behaviours
([#1061](https://github.com/cososo-ltd/solid-syslog/issues/1061)); each is fixed here
or confirmed as designed and documented. No defect is tracked at this release. Where
a platform diverges from a role's contract by design, its page says so.

### Verifying this release

Six assets are attached: the CycloneDX SBOM, the content-tree SHA-256 and the offline
documentation bundle, each with a cosign signature bundle. Signing is keyless via
GitHub OIDC; there is no personal key. Commands:
[`docs/security/release-verification.md` at `v0.3.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.3.0/docs/security/release-verification.md).

### ⚠ BREAKING CHANGES

* the POSIX message-queue buffer creates its own queue, at the library's message size ([#1078](https://github.com/cososo-ltd/solid-syslog/issues/1078))

### Features

* a sender reports the records it drops ([#1079](https://github.com/cososo-ltd/solid-syslog/issues/1079)) ([a800364](https://github.com/cososo-ltd/solid-syslog/commit/a800364f237ea8c7726c89158045d43c1dd8da86))
* every axis of an error event names itself ([#1039](https://github.com/cososo-ltd/solid-syslog/issues/1039)) ([5e96a25](https://github.com/cososo-ltd/solid-syslog/commit/5e96a2595b1c936c1e5356f15c1bca706b12576a))
* every File and network pack reports the failing call and its native code ([#1052](https://github.com/cososo-ltd/solid-syslog/issues/1052)) ([cce9a8f](https://github.com/cososo-ltd/solid-syslog/commit/cce9a8f995d2a8d08eabb5df2fbe0dd0865b25e6))
* S41.01 Core builds for VxWorks 6.4 and boots in QEMU Malta ([#937](https://github.com/cososo-ltd/solid-syslog/issues/937)) ([02115ab](https://github.com/cososo-ltd/solid-syslog/commit/02115abbddde9084a14fce35d0b662553a7cb8ce))
* S41.02 VxWorks 6.4 pack skeleton and mutex ([#932](https://github.com/cososo-ltd/solid-syslog/issues/932)) ([2bcd6c8](https://github.com/cososo-ltd/solid-syslog/commit/2bcd6c818bb066e1eb72747f8d2c389b6a5230d3))
* S41.03 VxWorks 6.4 UDP datagram and IPv4 resolver ([#939](https://github.com/cososo-ltd/solid-syslog/issues/939)) ([ca677f0](https://github.com/cososo-ltd/solid-syslog/commit/ca677f0489dcebda627eb2fde8a209b25e168df8))
* S41.07 remote runner for the VxWorks 6.4 QEMU target ([#940](https://github.com/cososo-ltd/solid-syslog/issues/940)) ([f5399cb](https://github.com/cososo-ltd/solid-syslog/commit/f5399cb235550aad035d60f2c51eee63c4a7f29a))
* S41.09 VxWorks 6.4 atomic counter ([#960](https://github.com/cososo-ltd/solid-syslog/issues/960)) ([23ee76e](https://github.com/cososo-ltd/solid-syslog/commit/23ee76e51aa6ff7e5327b98e912ca152284d2794))
* S41.10 VxWorks 6.4 clock, uptime, hostname and sleep ([#956](https://github.com/cososo-ltd/solid-syslog/issues/956)) ([f27408d](https://github.com/cososo-ltd/solid-syslog/commit/f27408d10cbf998d17736358045cc47f0c51d5f8))
* S41.11 VxWorks 6.4 TCP stream ([#961](https://github.com/cososo-ltd/solid-syslog/issues/961)) ([67a86c3](https://github.com/cososo-ltd/solid-syslog/commit/67a86c3e4913a94289f68b7309fbff667f3713ca))
* S41.12 VxWorks 6.4 file, for the store ([#968](https://github.com/cososo-ltd/solid-syslog/issues/968)) ([b45e937](https://github.com/cososo-ltd/solid-syslog/commit/b45e937b2aebbdd6f99121ad9f8825cc8680b72f))
* S41.14 VxWorks 6.4 store on HRFS as well as dosFs ([#970](https://github.com/cososo-ltd/solid-syslog/issues/970)) ([195d3e7](https://github.com/cososo-ltd/solid-syslog/commit/195d3e79319794a669fefe2d6f1285ef931bbfe9))
* S41.15 VxWorks 6.4 file and store report the file system call that failed ([#976](https://github.com/cososo-ltd/solid-syslog/issues/976)) ([87da5fb](https://github.com/cososo-ltd/solid-syslog/commit/87da5fb396e7ece92b639febe1a9b331c0aae1bc))
* S41.16 VxWorks 6.4 datagram returns SENT only once the next hop is resolved ([#988](https://github.com/cososo-ltd/solid-syslog/issues/988)) ([4d15707](https://github.com/cososo-ltd/solid-syslog/commit/4d15707a27fe2ecc55997446bab06b370455decd))
* S42.01 the Plus-TCP datagram returns SENT only once the next hop is resolved ([#1036](https://github.com/cososo-ltd/solid-syslog/issues/1036)) ([69d4fe6](https://github.com/cososo-ltd/solid-syslog/commit/69d4fe66c80c4637f966c477c6b23fcf73b0151e))
* S43.01 the store freezes on its first media fault ([#1011](https://github.com/cososo-ltd/solid-syslog/issues/1011)) ([697a99d](https://github.com/cososo-ltd/solid-syslog/commit/697a99d76d7e6a9af3e047f69f5cd434f00ecb11))
* S43.02 the store discards a record that fails verification and carries on ([#1013](https://github.com/cososo-ltd/solid-syslog/issues/1013)) ([14f3da9](https://github.com/cososo-ltd/solid-syslog/commit/14f3da92db35b2b168dd3084ad47e54e9199d582))
* S43.03 a security policy's OpenRecord says whether it opened, rejected, or could not run ([#1014](https://github.com/cososo-ltd/solid-syslog/issues/1014)) ([57ea219](https://github.com/cososo-ltd/solid-syslog/commit/57ea21966bee69a86bbf6172d20e22e39b2704c3))
* S43.04 the store reports once when records start being lost ([#1015](https://github.com/cososo-ltd/solid-syslog/issues/1015)) ([8561254](https://github.com/cososo-ltd/solid-syslog/commit/85612548b28781f010711baf252bd58913f607c3))
* S43.05 buffers report once when records start being lost ([#1016](https://github.com/cososo-ltd/solid-syslog/issues/1016)) ([9dfdf91](https://github.com/cososo-ltd/solid-syslog/commit/9dfdf919c988a0043d569bad2b3d991ddb30d4d1))
* S43.07 with a store that keeps nothing, Service stops at the first failed send ([#1022](https://github.com/cososo-ltd/solid-syslog/issues/1022)) ([cfef5f1](https://github.com/cososo-ltd/solid-syslog/commit/cfef5f1fe7fa14b88c93fc2e4332a679f545504e))
* S43.08 the discard policy is set once, on the logger ([#1025](https://github.com/cososo-ltd/solid-syslog/issues/1025)) ([b1d8d59](https://github.com/cososo-ltd/solid-syslog/commit/b1d8d59bf844152631081bd4d003b44290d27637))
* S43.10 File Size reports failure rather than an empty file ([#1027](https://github.com/cososo-ltd/solid-syslog/issues/1027)) ([212fc60](https://github.com/cososo-ltd/solid-syslog/commit/212fc602f22e0879e4f7540b935ae10f178f6d6a))
* S43.11 buffers apply the discard policy ([#1028](https://github.com/cososo-ltd/solid-syslog/issues/1028)) ([20ea7f8](https://github.com/cososo-ltd/solid-syslog/commit/20ea7f8e9db6160682227b9b1befad0aae8713c8))
* the error event carries the platform's native code as a field ([#1042](https://github.com/cososo-ltd/solid-syslog/issues/1042)) ([436454d](https://github.com/cososo-ltd/solid-syslog/commit/436454d320f71dc5a64dc2f1d74432f2708e6f97))
* the integrator states the IPv4 payload limit where the stack cannot discover the path MTU ([#1035](https://github.com/cososo-ltd/solid-syslog/issues/1035)) ([4c73ade](https://github.com/cososo-ltd/solid-syslog/commit/4c73adee8a53b42ede28dd5957c7ee715a254d17))
* VxWorks 6.4 platform support ([6819c2b](https://github.com/cososo-ltd/solid-syslog/commit/6819c2b4f7f5752822424624bdb18eac1c3292bf))


### Bug Fixes

* every File Delete counts an absent path as removed ([#1072](https://github.com/cososo-ltd/solid-syslog/issues/1072)) ([a8df857](https://github.com/cososo-ltd/solid-syslog/commit/a8df857fc79df9611f6c693742b080e91c35506b))
* every TCP stream bounds the connect deadline at five minutes ([#1031](https://github.com/cososo-ltd/solid-syslog/issues/1031)) ([fa83da7](https://github.com/cososo-ltd/solid-syslog/commit/fa83da757b10d24eb80bae4752f825b68d7c5b77))
* every transport refuses Open while it is already open, and reports it ([#1049](https://github.com/cososo-ltd/solid-syslog/issues/1049)) ([a01cc8e](https://github.com/cososo-ltd/solid-syslog/commit/a01cc8ed3f1bfdecef9ae0a409510739b9998cba))
* no stream takes a record after the collector has closed the connection ([#1053](https://github.com/cososo-ltd/solid-syslog/issues/1053)) ([dac9961](https://github.com/cososo-ltd/solid-syslog/commit/dac9961493f6d1acc300e2059c450666f87213ee))
* SolidSyslogBlockStore_Create refuses a NULL config or BlockDevice ([#1075](https://github.com/cososo-ltd/solid-syslog/issues/1075)) ([b685658](https://github.com/cososo-ltd/solid-syslog/commit/b68565858257931c325b6536e46c9a88be22bc3c))
* the block store refuses a security policy whose trailer does not fit ([#1074](https://github.com/cososo-ltd/solid-syslog/issues/1074)) ([26d5acc](https://github.com/cososo-ltd/solid-syslog/commit/26d5acc728f33b7660697086da530b7363556e92))
* the block store's used bytes follow occupancy again after a refusal ([#1032](https://github.com/cososo-ltd/solid-syslog/issues/1032)) ([7b6c76b](https://github.com/cososo-ltd/solid-syslog/commit/7b6c76b5274c5c67e11fd5e95ed052c0cd906b48))
* the lwIP Raw resolvers refuse an IPv6 answer the transports cannot send to ([#1045](https://github.com/cososo-ltd/solid-syslog/issues/1045)) ([a70d9ad](https://github.com/cososo-ltd/solid-syslog/commit/a70d9ada5600f52d944aaef19ef5371199754c0a))
* the lwIP Sockets stream compiles only where lwip_select exists ([#1073](https://github.com/cososo-ltd/solid-syslog/issues/1073)) ([abe68f2](https://github.com/cososo-ltd/solid-syslog/commit/abe68f2e7cceb166ee3790baa7de9dba105a3459))
* the Mbed TLS stream tells the library it is deliberately not naming the peer ([#1044](https://github.com/cososo-ltd/solid-syslog/issues/1044)) ([89a6d99](https://github.com/cososo-ltd/solid-syslog/commit/89a6d99ea649e123a6e04d3369613429618683b6))
* the OpenSSL stream names a fingerprint mismatch ahead of an expired issuer ([#1034](https://github.com/cososo-ltd/solid-syslog/issues/1034)) ([29631ed](https://github.com/cososo-ltd/solid-syslog/commit/29631ed3ee497e65681f6441c9f26a0fc5853eeb)), closes [#919](https://github.com/cososo-ltd/solid-syslog/issues/919)
* the OpenSSL stream raises its TLS floors and keeps a stricter setting ([#1076](https://github.com/cososo-ltd/solid-syslog/issues/1076)) ([aab701c](https://github.com/cososo-ltd/solid-syslog/commit/aab701c583077e588fbc0c6c023b960a9d8afbe1))
* the POSIX message-queue buffer creates its own queue, at the library's message size ([#1078](https://github.com/cososo-ltd/solid-syslog/issues/1078)) ([0a2cd3c](https://github.com/cososo-ltd/solid-syslog/commit/0a2cd3c3b322c07778fb9815c2b0b7ce395b8c88))
* the POSIX TCP stream derives its user timeout from the keepalive tunables ([#1077](https://github.com/cososo-ltd/solid-syslog/issues/1077)) ([3c99803](https://github.com/cososo-ltd/solid-syslog/commit/3c9980361a09fc503e33010dc0d07dcc1d672d60))
* the TLS handshake polls every 10 ms, so a coarse sleep stretches its budget less ([#1069](https://github.com/cososo-ltd/solid-syslog/issues/1069)) ([bb33aa6](https://github.com/cososo-ltd/solid-syslog/commit/bb33aa63db619fa7761fb4ca35cbec6754ae00c3))
* VxWorks 6.4 Delete answers removed only for a removed or absent path ([#1040](https://github.com/cososo-ltd/solid-syslog/issues/1040)) ([44f243f](https://github.com/cososo-ltd/solid-syslog/commit/44f243f72cd907ec3c2dbecaef4a0db12524291d))
* VxWorks 6.4 Exists asks stat, not open, whether a path is there ([#1041](https://github.com/cososo-ltd/solid-syslog/issues/1041)) ([7019a30](https://github.com/cososo-ltd/solid-syslog/commit/7019a30dbbb07d31e7371879ba99b034b2c83d1d))
* VxWorks 6.4 review sweep - resolver, runner hardening, and comments and docs said once ([#981](https://github.com/cososo-ltd/solid-syslog/issues/981)) ([bd687bc](https://github.com/cososo-ltd/solid-syslog/commit/bd687bc3918b525c1f5efb26eed82e585cce9614))

## [0.2.0](https://github.com/cososo-ltd/solid-syslog/compare/v0.1.0...v0.2.0) (2026-09-28)

The TLS release. 0.2.0 lets a device authorise its collector by certificate
fingerprint (RFC 5425 section 5.1), with no CA involved, and gives each TLS pack a
credentials role that fetches trust anchors, client credential and pins at each
connection. The cipher policy now binds the connection negotiated. Every limitation
0.1.0 shipped with is closed, and lwIP Sockets API, CMSIS-RTOS2 and LittleFS are
added.

Still 0.x: the label describes platform breadth and the absence of field
integrations, not the maturity of the code. This release breaks the public API; every
break is under *Before you upgrade*.

### Before you upgrade

These break source compatibility with 0.1.0:

- **Error enums by role.** The per-pack `SolidSyslog<Pack><Class>Errors` enums
  for the Address, Datagram, Resolver, File, Mutex and AtomicCounter roles are
  replaced by `SolidSyslog<Role>Errors`, and their constants by
  `SOLIDSYSLOG_<ROLE>_ERROR_*`. The values are unchanged, so a handler matching
  on numbers is unaffected. The TCP streams, the TLS streams and the crypto
  roles each have one set of codes too.
- **`ErrorSource` names.** Every `*ErrorSource` object gains the `SolidSyslog`
  prefix: `UdpSenderErrorSource` becomes `SolidSyslogUdpSenderErrorSource`. A
  handler that matches on source identity must use the new names.
- **TLS stream configuration.** The OpenSSL and Mbed TLS streams take a
  credentials source instead of certificate and key fields, and take their peer
  name and cipher policy from a per-connection profile. The TLS setup pages show
  the new wiring.

Documentation corrected, where the old text would have cost you:

- A consumer of the OpenSSL pack links `OpenSSL::SSL OpenSSL::Crypto` alongside
  `SolidSyslog`. The library does not link OpenSSL for you, and the docs said it
  did.
- A structured data element registered in `SolidSyslogConfig.Sd[]`, and the
  array itself, must outlive the logger, not only the call that creates it.
- FreeRTOS-Plus-TCP needs `ipconfigUSE_DNS=1` even when the collector is given as
  a numeric address.
- The POSIX pack needs Linux, not just a POSIX system.
- LittleFS has no usable default for `block_cycles`. Set it.
- A per-platform CMake switch such as `-DSOLIDSYSLOG_LWIPRAW=ON` takes effect
  only when `SOLIDSYSLOG_PLATFORMS` is `Auto`.
- A stored record that fails verification on read is discarded without a report,
  and shows at the collector as a gap in the sequence number. 0.1.0's IEC 62443
  and CRA pages said it was reported.

### RFC compliance at this release

| RFC | Total | Supported | Partial | Not Met | N/A |
|---|---|---|---|---|---|
| RFC 5424 | 40 | 33 | 0 | 0 | 7 |
| RFC 5425 | 21 | 16 | 0 | 0 | 5 |
| RFC 5426 | 16 | 7 | 0 | 0 | 9 |
| RFC 6587 | 8 | 7 | 0 | 0 | 1 |

RFC 5425 is now met throughout.
- **section 5.1**, authorising a peer by certificate fingerprint, moves from Not Met to
  Supported.
- **section 4.2.3** moves from Partial to Supported now that the cipher policy binds the
  connection, and gains a row for session resumption.

RFC 5426 has one row fewer because its two section 3.2 rows are now one. No clause
changed status. RFC 5424 and RFC 6587 are unchanged.

The maintainer's assessment, not a certification; each status assumes a conforming
platform supplying the roles it needs. The full matrix:
[`docs/rfc-compliance.md` at `v0.2.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.2.0/docs/rfc-compliance.md).

### Known limitations

Every limitation 0.1.0 shipped with is resolved.

The pre-release audit found three, each disclosed on the affected platform's page or
in the compliance guides:

- [#919](https://github.com/cososo-ltd/solid-syslog/issues/919) - the OpenSSL
  stream reports an expired issuer ahead of a pin that matches nothing, where the
  contract puts the pin first. The peer is refused either way; only the reported
  code differs. Tracked for 0.3.0.
- [#921](https://github.com/cososo-ltd/solid-syslog/issues/921) - a stored record
  that fails verification on read, and a failed store write on most file
  backends, reach no error handler. Tracked for 0.3.0.
- [#842](https://github.com/cososo-ltd/solid-syslog/issues/842) - on an lwIP
  build with IPv6 enabled, the lwIP Raw API resolver accepts an IPv6 literal the
  datagram can never send to, so every send fails without saying why. Give the
  collector as an IPv4 address.

The Mbed TLS page also states three properties of Mbed TLS rather than of this
library:
- validity dates are checked only where the build carries a clock;
- an address literal can also match a DNS name spelling the same digits;
- the X.509 profile is the linked library's default unless `CertProfile` is set.

### Verifying this release

Six assets are attached: the CycloneDX SBOM, the content-tree SHA-256 and the offline
documentation bundle, each with a cosign signature bundle. Signing is keyless via
GitHub OIDC; there is no personal key. The documentation bundle is new: the
documentation at this tag, readable with no server and no network. Commands:
[`docs/security/release-verification.md` at `v0.2.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.2.0/docs/security/release-verification.md).

### ⚠ BREAKING CHANGES

* the per-pack enums SolidSyslog<Pack><Class>Errors for the Address, Datagram, Resolver, File, Mutex and AtomicCounter roles are replaced by enum SolidSyslog<Role>Errors, and their SOLIDSYSLOG_<PACK>_<CLASS>_ERROR_* constants by SOLIDSYSLOG_<ROLE>_ERROR_*. The values are unchanged, so a handler matching on numbers is unaffected.
* give the TCP streams one set of detail codes ([#863](https://github.com/cososo-ltd/solid-syslog/issues/863))
* S39 give the crypto roles their detail codes from Core ([#818](https://github.com/cososo-ltd/solid-syslog/issues/818))
* S39 give the TLS-stream role one portable error enum ([#814](https://github.com/cososo-ltd/solid-syslog/issues/814))
* S39 supply the TLS profile per connection, and bind cipher policy ([#812](https://github.com/cososo-ltd/solid-syslog/issues/812))
* the Mbed TLS stream asks a credentials source for its material ([#802](https://github.com/cososo-ltd/solid-syslog/issues/802))
* every *ErrorSource object declared in a public *Errors.h header gains the SolidSyslog prefix, so UdpSenderErrorSource becomes SolidSyslogUdpSenderErrorSource and the rest follow. An error handler that matches on source identity, event->Source == &UdpSenderErrorSource, must be updated to the new name. The matching rule itself is unchanged.
* the OpenSSL stream asks a credentials source for its material ([#799](https://github.com/cososo-ltd/solid-syslog/issues/799))

### Features

* a credentials role for each TLS pack ([#797](https://github.com/cososo-ltd/solid-syslog/issues/797)) ([7e446d0](https://github.com/cososo-ltd/solid-syslog/commit/7e446d05ef070a822928c1494c84f6b63f1c5f68))
* an Mbed TLS credentials backend that parses PEM per connection ([#803](https://github.com/cososo-ltd/solid-syslog/issues/803)) ([9ca9184](https://github.com/cososo-ltd/solid-syslog/commit/9ca918454e1acabd7b1dcbca311d4c27e2d46e34))
* expose an optional Mbed TLS certificate profile ([#908](https://github.com/cososo-ltd/solid-syslog/issues/908)) ([8f24d9b](https://github.com/cososo-ltd/solid-syslog/commit/8f24d9bfedd3987f472d71eb8b4c04f6cb4541f4))
* give the TCP keepalive timings one set of tunables ([#847](https://github.com/cososo-ltd/solid-syslog/issues/847)) ([28dcdb2](https://github.com/cososo-ltd/solid-syslog/commit/28dcdb2918f22cfba827a133d963b5dd942c4ef6))
* report which step of a failed TCP connect gave up ([#865](https://github.com/cososo-ltd/solid-syslog/issues/865)) ([85af38d](https://github.com/cososo-ltd/solid-syslog/commit/85af38d830a666f4b1766c0090d94bd337b939d4))
* S35.01 lwIP Sockets Address and Resolver ([#886](https://github.com/cososo-ltd/solid-syslog/issues/886)) ([3f526b3](https://github.com/cososo-ltd/solid-syslog/commit/3f526b3b407cc9b1c0502a4986281356bf73f92d))
* S35.02 lwIP Sockets Datagram and TcpStream ([#887](https://github.com/cososo-ltd/solid-syslog/issues/887)) ([863aa3f](https://github.com/cososo-ltd/solid-syslog/commit/863aa3fe081587a240dd5203eb44acfdacf6533f))
* S35.03 run the BDD target's network through the lwIP Sockets API ([#893](https://github.com/cososo-ltd/solid-syslog/issues/893)) ([33a733f](https://github.com/cososo-ltd/solid-syslog/commit/33a733f6d4fd419275637e23cd0a7ec2712b699b))
* S36.01 a LittleFS File adapter ([#877](https://github.com/cososo-ltd/solid-syslog/issues/877)) ([032d322](https://github.com/cososo-ltd/solid-syslog/commit/032d322eb3c76b10e69ed366159f7825d53cd24d))
* S36.03 run the BDD target's store on LittleFS ([#881](https://github.com/cososo-ltd/solid-syslog/issues/881)) ([6174804](https://github.com/cososo-ltd/solid-syslog/commit/6174804924f0e5f37c9572a24ba582a11e94ae94))
* S39 authorise a TLS peer by certificate fingerprint (Core + OpenSSL) ([#806](https://github.com/cososo-ltd/solid-syslog/issues/806)) ([f3e7445](https://github.com/cososo-ltd/solid-syslog/commit/f3e74456c006802cedde28f9acf1bc583b2f5446))
* S39 authorise a TLS peer by certificate fingerprint (Mbed TLS) ([#808](https://github.com/cososo-ltd/solid-syslog/issues/808)) ([7bb982a](https://github.com/cososo-ltd/solid-syslog/commit/7bb982a2d18be97abb95c5b1dd7c4b1960865729))
* S39 detect a TLS configuration change from the stream ([#809](https://github.com/cososo-ltd/solid-syslog/issues/809)) ([ebc17c9](https://github.com/cososo-ltd/solid-syslog/commit/ebc17c9685f6f444d1f99fca31be3c8553b9a99d))
* S39 supply the TLS profile per connection, and bind cipher policy ([#812](https://github.com/cososo-ltd/solid-syslog/issues/812)) ([804764e](https://github.com/cososo-ltd/solid-syslog/commit/804764e8d4e4c385750cd7e432c6290edc064457))
* S40.01 add the fourth BDD target and its lanes ([#868](https://github.com/cososo-ltd/solid-syslog/issues/868)) ([bf0f792](https://github.com/cososo-ltd/solid-syslog/commit/bf0f792eeabb5e15593228aa5d8cf79192793e28))
* S40.02 a CMSIS-RTOS2 Mutex ([#871](https://github.com/cososo-ltd/solid-syslog/issues/871)) ([eed100c](https://github.com/cososo-ltd/solid-syslog/commit/eed100ccde9b50deaced750eb0b469c7c60fd6a1))
* S40.03 a CMSIS-RTOS2 uptime that survives its own tick rollover ([#872](https://github.com/cososo-ltd/solid-syslog/issues/872)) ([7be7d51](https://github.com/cososo-ltd/solid-syslog/commit/7be7d512d27c4ab4a56a1e0e8382675ab623f111))
* S40.04 run the BDD target's OS primitives through CMSIS-RTOS2 ([#876](https://github.com/cososo-ltd/solid-syslog/issues/876)) ([4da6840](https://github.com/cososo-ltd/solid-syslog/commit/4da6840d7f3bfac9c8c4389956909a35b4092518))
* the Mbed TLS stream asks a credentials source for its material ([#802](https://github.com/cososo-ltd/solid-syslog/issues/802)) ([f9db5f5](https://github.com/cososo-ltd/solid-syslog/commit/f9db5f5c8245a7f7cb38251bf1223b2e5e3beb1f))
* the OpenSSL stream asks a credentials source for its material ([#799](https://github.com/cososo-ltd/solid-syslog/issues/799)) ([c6720e3](https://github.com/cososo-ltd/solid-syslog/commit/c6720e39b09a445ceb997ea9e00ddfb5fcf495db))


### Bug Fixes

* carry FreeRTOS uptime past the tick counter's own rollover ([#844](https://github.com/cososo-ltd/solid-syslog/issues/844)) ([bbff2b0](https://github.com/cososo-ltd/solid-syslog/commit/bbff2b0fd904d223d0249b22508a28fa89e4fbc4))
* check the Mbed TLS client key against its certificate ([#790](https://github.com/cososo-ltd/solid-syslog/issues/790)) ([05e8e68](https://github.com/cososo-ltd/solid-syslog/commit/05e8e68a4def8c8323fe0bb0516d5155bb7f89f3))
* check the wiring four Create functions cannot work without ([#791](https://github.com/cososo-ltd/solid-syslog/issues/791)) ([35446ab](https://github.com/cososo-ltd/solid-syslog/commit/35446ab13e8c4178dff8bfa0ab9aa1e824e88a8d))
* class-qualify the file-scope macros in the File adapters ([#882](https://github.com/cososo-ltd/solid-syslog/issues/882)) ([cff8310](https://github.com/cososo-ltd/solid-syslog/commit/cff83108551cf122768b3590ce92b4f37b46e475))
* name the check that refused a TLS handshake ([#792](https://github.com/cososo-ltd/solid-syslog/issues/792)) ([1201eb4](https://github.com/cososo-ltd/solid-syslog/commit/1201eb40d2a8ae126538de37cb06f6bd740d3ee9))
* report a client credential a TLS stream cannot present, and keep delivering ([#788](https://github.com/cososo-ltd/solid-syslog/issues/788)) ([c5c7e3f](https://github.com/cososo-ltd/solid-syslog/commit/c5c7e3f5620d423bf87e3c4153435abd0798cc20))
* report a mutual-TLS credential the Mbed TLS stream cannot present ([#785](https://github.com/cososo-ltd/solid-syslog/issues/785)) ([0522448](https://github.com/cososo-ltd/solid-syslog/commit/0522448a8e081d6b5886ea56e71ebf4de92db605))
* report an unroutable destination as a connect that never started ([#869](https://github.com/cososo-ltd/solid-syslog/issues/869)) ([c9f0e35](https://github.com/cososo-ltd/solid-syslog/commit/c9f0e35b3eba9c1db2b4bfa6fdde57c0f62c2805))
* S39 stop a closed lwIP pcb reaching the stream that replaced it ([#822](https://github.com/cososo-ltd/solid-syslog/issues/822)) ([20a1cce](https://github.com/cososo-ltd/solid-syslog/commit/20a1cce5d295fa7550f0a83a36bf9fb44f64f676))
* S39.01 close the findings from the E39 closing security audit ([#828](https://github.com/cososo-ltd/solid-syslog/issues/828)) ([4d07865](https://github.com/cososo-ltd/solid-syslog/commit/4d07865d68cb165dd0dcc86dbb2407d41962caec))
* S39.01 name an allocation failure in the linked TLS library, and act on the integration field report ([#831](https://github.com/cososo-ltd/solid-syslog/issues/831)) ([2878e46](https://github.com/cososo-ltd/solid-syslog/commit/2878e46a6b37055d4dc3ac61ea062424db95dfcf))
* S39.01 pin what the TLS adapters inherited, and rewrite the TLS docs ([#829](https://github.com/cososo-ltd/solid-syslog/issues/829)) ([8cb0281](https://github.com/cososo-ltd/solid-syslog/commit/8cb0281456cf054124b678776388ad01c629c983))
* S39.04 report an address that does not match as a name mismatch, found by the TLS matrix ([#821](https://github.com/cososo-ltd/solid-syslog/issues/821)) ([ff9f7c4](https://github.com/cososo-ltd/solid-syslog/commit/ff9f7c440ec267cefdfc3a9e283cd0d9e711ab32))
* trim an over-large datagram on a platform that cannot name one ([#841](https://github.com/cososo-ltd/solid-syslog/issues/841)) ([ee2365c](https://github.com/cososo-ltd/solid-syslog/commit/ee2365c9f8630182bf7dc83523fad2b3d5ef1c0a))


### Refactoring

* give every platform role one set of detail codes ([#866](https://github.com/cososo-ltd/solid-syslog/issues/866)) ([8e8d3e4](https://github.com/cososo-ltd/solid-syslog/commit/8e8d3e420c85ca5c66a47230daa4a148484b0f7a))
* give the TCP streams one set of detail codes ([#863](https://github.com/cososo-ltd/solid-syslog/issues/863)) ([b612a1d](https://github.com/cososo-ltd/solid-syslog/commit/b612a1da5469ef39b36698b1efda1689d89a98c4))
* prefix the public error sources ([#801](https://github.com/cososo-ltd/solid-syslog/issues/801)) ([047d94a](https://github.com/cososo-ltd/solid-syslog/commit/047d94ababb4bc801a1808e28bd00f08a905be28))
* S39 give the crypto roles their detail codes from Core ([#818](https://github.com/cososo-ltd/solid-syslog/issues/818)) ([5344bf7](https://github.com/cososo-ltd/solid-syslog/commit/5344bf75d57c3aff5455a73ef6dfe1bfa8ea0999))
* S39 give the TLS-stream role one portable error enum ([#814](https://github.com/cososo-ltd/solid-syslog/issues/814)) ([b6ef7a3](https://github.com/cososo-ltd/solid-syslog/commit/b6ef7a36be75e7fe81423fc8efc02fa9c7255227))

## 0.1.0 (2026-08-18)

First public release. SolidSyslog is a structured syslog client library for
embedded and industrial systems, giving a shipping product the security audit trail
the EU Cyber Resilience Act and IEC 62443 expect. Everything here is new; the
generated change list begins at 0.2.0.

0.x describes platform breadth and the absence of field integrations, not the
maturity of the code. The public API changes before 1.0.0 only if integration
feedback or a security fix requires it.

### What ships

- RFC 5424 structured formatting over UDP (RFC 5426), TCP (RFC 6587), and TLS
  or mutual TLS (RFC 5425)
- Asynchronous buffering and rotating block store-and-forward
- At-rest record protection: CRC-16 against accidental corruption, HMAC-SHA256
  for tamper evidence, AES-256-GCM for authenticated encryption
- C99, no dynamic allocation. Every instance lives in a static pool sized at
  compile time. Every platform dependency (network stack, TLS library,
  filesystem, OS primitives, clock) is injected behind a vtable; Core carries
  no reference to any of them. MISRA C:2012 informed
- Source only; there are no binary artefacts

Platforms: Posix, Windows, FreeRTOS, FreeRTOS-Plus-TCP, lwIP (Raw API),
OpenSSL, Mbed TLS, FatFs, FreeRTOS-Plus-FAT, C11 atomics.

### RFC compliance at this release

| RFC | Total | Supported | Partial | Not Met | N/A |
|---|---|---|---|---|---|
| RFC 5424 | 40 | 33 | 0 | 0 | 7 |
| RFC 5425 | 20 | 13 | 1 | 1 | 5 |
| RFC 5426 | 17 | 8 | 0 | 0 | 9 |
| RFC 6587 | 8 | 7 | 0 | 0 | 1 |

The maintainer's assessment, not a certification; each status assumes a conforming
platform supplying the roles it needs. The full matrix:
[`docs/rfc-compliance.md` at `v0.1.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.1.0/docs/rfc-compliance.md).

### Known limitations

Found by a pre-release audit of the documentation against the code. Each is
disclosed where the reader meets it, and all are tracked for 0.2.0.

TLS divergences from the contract in
[`docs/tls.md`](https://github.com/cososo-ltd/solid-syslog/blob/v0.1.0/docs/tls.md):

- [#731](https://github.com/cososo-ltd/solid-syslog/issues/731) - an expired
  peer certificate stops delivery, where the contract says report and continue
- [#732](https://github.com/cososo-ltd/solid-syslog/issues/732) - four
  `<Class>_Create` functions accept a configuration they cannot work without and
  report nothing
- [#733](https://github.com/cososo-ltd/solid-syslog/issues/733) - the cipher
  policy an integrator sets does not bind the connection that is negotiated
- [#734](https://github.com/cososo-ltd/solid-syslog/issues/734) - a
  half-supplied client credential stops delivery on the OpenSSL stream
- [#718](https://github.com/cososo-ltd/solid-syslog/issues/718) - the Mbed TLS
  stream discards the mutual-TLS credential install result, allowing a silent
  downgrade to server-authenticated TLS
- [#719](https://github.com/cososo-ltd/solid-syslog/issues/719) - the Mbed TLS
  stream does not validate the mutual-TLS key against its certificate
- [#753](https://github.com/cososo-ltd/solid-syslog/issues/753) - a peer cannot
  yet be authorised by certificate fingerprint (RFC 5425 section 5.1)

Transport:

- [#736](https://github.com/cososo-ltd/solid-syslog/issues/736) - an oversize
  datagram is lost on a platform that cannot detect oversize. Not reachable at
  the default message size; it requires `SOLIDSYSLOG_MAX_MESSAGE_SIZE` raised
  above the payload the datagram reports
- [#743](https://github.com/cososo-ltd/solid-syslog/issues/743) - TCP keepalive
  timings are file-scope constants rather than tunables, so dead-peer detection
  differs by two orders of magnitude across adapters
- [#755](https://github.com/cososo-ltd/solid-syslog/issues/755) - FreeRTOS
  `sysUpTime` wraps early at tick rates that do not divide 100, including the
  1000 Hz default

The report-and-continue posture behind the TLS items is argued in
[`docs/tls.md`](https://github.com/cososo-ltd/solid-syslog/blob/v0.1.0/docs/tls.md).
It is reasoned rather than field-tested.

### Verifying this release

Four assets are attached: the CycloneDX SBOM, the content-tree SHA-256 and a cosign
signature bundle for each. Signing is keyless via GitHub OIDC; there is no personal
key. Commands:
[`docs/security/release-verification.md` at `v0.1.0`](https://github.com/cososo-ltd/solid-syslog/blob/v0.1.0/docs/security/release-verification.md).
