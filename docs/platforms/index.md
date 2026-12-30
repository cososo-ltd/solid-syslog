# Platforms

A platform is a set of adapters wrapping one upstream thing - a network stack, a
TLS library, a filesystem, an OS - behind the library's vtables. Compile the ones
your target needs; every unfilled role falls back to a Core Null object.

Read across a row for what a platform gives you, down a column for who provides a
capability. Capabilities are coarser than [roles](../roles/index.md): TLS is the
Stream role with a TLS backend, and time / host are plain callbacks rather than a
vtable.

## Capability matrix

| Platform | Wraps | Network | TLS | At-rest crypto | Files | Raw flash | OS primitives | Time & host |
|---|---|:-:|:-:|:-:|:-:|:-:|:-:|:-:|
| [Posix](posix/index.md) | POSIX / BSD sockets | ● | | | ● | | ● | ● |
| [Windows](windows/index.md) | Win32 / Winsock | ● | | | ● | | ● | ● |
| [FreeRTOS](freertos/index.md) | FreeRTOS kernel | | | | | | ● | |
| [CMSIS-RTOS2](cmsisrtos/index.md) | CMSIS-RTOS2 API | | | | | | ● | |
| [VxWorks 6.4](vxworks64/index.md) | VxWorks 6.4 kernel API | ● | | | ● | | ● | ● |
| [Zephyr](zephyr/index.md) | Zephyr kernel, sockets API, filesystem layer, flash map and PSA Crypto | ● | ● | ● | ● | ● | ● | ● |
| [FreeRTOS-Plus-TCP](plustcp/index.md) | FreeRTOS-Plus-TCP | ● | | | | | | |
| [lwIP (Raw API)](lwipraw/index.md) | lwIP Raw API | ● | | | | | | |
| [lwIP (Sockets API)](lwipsocket/index.md) | lwIP Sockets API | ● | | | | | | |
| [OpenSSL](openssl/index.md) | OpenSSL ≥ 3.0 | | ● | ● | | | | |
| [Mbed TLS](mbedtls/index.md) | Mbed TLS | | ● | ● | | | | |
| [wolfSSL](wolfssl/index.md) | wolfSSL | | ● | ● | | | | |
| [FatFs](fatfs/index.md) | ChaN FatFs | | | | ● | | | |
| [LittleFS](littlefs/index.md) | LittleFS | | | | ● | | | |
| [FreeRTOS-Plus-FAT](plusfat/index.md) | FreeRTOS-Plus-FAT | | | | ● | | | |
| [C11 atomics](stdatomic/index.md) | `<stdatomic.h>` | | | | | | ● | |
| [SPI NOR flash](spinorflash/index.md) | An SPI NOR flash part, by its SFDP table | | | | | ● | | |

The at-rest-crypto column is the keyed policies (HMAC-SHA256, AES-256-GCM); the
unkeyed CRC-16 policy is Core.

A dot in the Network column is IPv4. Posix, Windows, lwIP (Raw API), lwIP
(Sockets API) and Zephyr also reach a collector on an IPv6 network, as their
pages describe.

OS primitives is what a kernel supplies: a mutex, an atomic counter, and the tick
count an uptime callback reports, though a dot there need not include an atomic
counter - only Windows, VxWorks 6.4, Zephyr and C11 atomics ship one. Time & host is
wall-clock time and host identity, which is the clock, hostname, process-id and
sleep callbacks; VxWorks 6.4 has no process-id callback, and Zephyr has neither
that nor a sleep callback. A bare kernel such as
FreeRTOS or CMSIS-RTOS2 gives the first without the second, so a target on one
still needs a clock, and a sleep wherever a backend takes one, from its
integrator.

The Raw flash column is a NOR flash a store keeps its blocks on directly, with
no filesystem and so no File beneath it.

The matrix has no column for the Channel role, which carries an event to the
logger from code isolated from it. Zephyr fills it for a thread in user mode,
and Posix for a second process.

The matrix has no column for the Buffer role either: Core ships the Passthrough
and Circular buffers, and Zephyr ships one that wraps another buffer.

Store and Structured Data are roles Core fills directly - they're under
[Roles](../roles/index.md), not here.

## Bring your own

No shipped platform for your target? Filling a role is implementing one vtable.
The [role pages](../roles/index.md) state each contract; [Porting](../porting.md)
is the full guide.

<!-- markdownlint-disable MD033 - the sticky is styled HTML (.postit-note in brand.css); md_in_html keeps its body as Markdown. -->

<div class="postit-note" markdown>
**Or let us do it.**

We build and support SolidSyslog platform adapters - your RTOS, network stack,
filesystem or crypto library - and the tests that prove them.
[Talk to us about it](https://www.cososo.co.uk/?service=solidsyslog#contact).
</div>

<!-- markdownlint-enable MD033 -->
