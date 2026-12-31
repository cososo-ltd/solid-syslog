# Zephyr

`Platform/Zephyr/` wraps the Zephyr kernel, its sockets API with its TLS
sockets, its filesystem layer, its flash map and PSA Crypto
([Zephyr documentation](https://docs.zephyrproject.org/latest/)). A Zephyr
application takes it through the repository's Zephyr module, which compiles
each class your Kconfig selects in your own build, against your Zephyr
workspace and its configuration.

Fills the Mutex, AtomicCounter, Buffer, Channel, Resolver, Datagram, Stream,
File, NorFlash and SecurityPolicy [roles](../../roles/index.md), plus the
address handle a transport reads back to send and the sysUpTime, clock and
hostname callbacks.
The buffer wraps another, for
[a service thread that waits](setup.md#a-service-thread-that-waits).
The stream is a TCP stream or a TLS one. The
[capability matrix](../index.md) shows which platform fills what.

## What it ships

## What your build must enable

Zephyr 4.4 or later: that release gave the socket constants the `ZSOCK_` and
`NET_` prefixes the pack is written to, and added `zsock_send_all`, which the
stream calls. The pack is built and tested in CI against Zephyr 4.5.1. No
other release is tested.
<!-- tested-against: 4.5.1 -->

The pack's headers are not held to C89, which Zephyr does not build an
application at. The policies' headers include `<psa/crypto.h>`, and the
stream's includes Zephyr's TLS credentials header.

`CONFIG_SOLIDSYSLOG=y` builds Core. Each class of the pack has a symbol of its
own, which is on wherever what the class needs is on:

| Symbol | Builds | Needs |
|---|---|---|
| `CONFIG_SOLIDSYSLOG_ZEPHYR_MUTEX` | the mutex | `MULTITHREADING` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_SIGNAL_BUFFER` | the buffer that gives a semaphore after each write | `MULTITHREADING` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_ATOMIC_COUNTER` | the atomic counter | nothing more |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_CHANNEL` | the channel | nothing more |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_SYS_UP_TIME` | the uptime callback | `SYS_CLOCK_EXISTS` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_CLOCK` | the clock callback | `SYS_CLOCK_EXISTS`, and `MINIMAL_LIBC_TIME` where the C library is Zephyr's minimal one |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_HOSTNAME` | the hostname callback | `NET_HOSTNAME_ENABLE` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_ADDRESS` | the address handle | `NET_IPV4` or `NET_IPV6` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_RESOLVER` | the resolver | the address handle and `NET_SOCKETS` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_DATAGRAM` | the UDP datagram | the address handle, `NET_SOCKETS` and `NET_UDP` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM` | the stream | the address handle, `NET_SOCKETS` and `NET_TCP` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION` | authorising a TLS peer by fingerprint, and the reason one was refused | the stream, `NET_SOCKETS_TLS_CERT_VERIFY_CALLBACK`, and `MBEDTLS_HAVE_TIME_DATE` or `CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_NO_VALIDITY_CHECK` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_FS_FILE` | the file | `FILE_SYSTEM` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_NOR_FLASH` | the NOR flash | `FLASH`, `FLASH_MAP` and `FLASH_PAGE_LAYOUT` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_HMAC_SHA256_POLICY` | the HMAC-SHA256 policy | `PSA_CRYPTO`, `PSA_WANT_ALG_HMAC`, `PSA_WANT_ALG_SHA_256` and `PSA_WANT_KEY_TYPE_HMAC` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_AES_GCM_POLICY` | the AES-256-GCM policy | `PSA_CRYPTO`, `PSA_WANT_ALG_GCM` and `PSA_WANT_KEY_TYPE_AES` |
| `CONFIG_SOLIDSYSLOG_LOGGER` | a logger created and wired from Kconfig | the mutex, the atomic counter, the resolver, the three callbacks, and the datagram or the stream |

`CONFIG_SOLIDSYSLOG_LOGGER` is off unless you turn it on. [A logger from prj.conf](setup.md#a-logger-from-prjconf) has what
it builds.

The stream has no symbol for TLS. A TLS stream in a build without
`NET_SOCKETS_SOCKOPT_TLS` is created, and fails each Open with a report,
because Zephyr refuses the socket.

A class whose needs are off is not built, so asking for it is a link error
rather than a silent no-op. A class that is built and never created costs
nothing in the image: the linker drops it.

The adapters call the `zsock_`-prefixed entry points, so they do not depend on
the unprefixed socket names being built in.

## The mutex is a k_mutex

The mutex initialises a `k_mutex` in its own pool slot, so you supply no
storage for it. What Zephyr says of a `k_mutex` holds for the buffer it guards:

- The thread that holds it may lock it again.
- Its holder inherits the priority of a higher-priority thread that waits for
  it, up to `CONFIG_PRIORITY_CEILING`.
- It is not for an interrupt handler, so nothing that takes it may be called
  from one.

Zephyr has no call that deletes a mutex. Destroy releases the pool slot and
nothing else, so do not destroy a mutex that is held or waited on.

## The counter works on every core

The sequenceId counter is a compare-and-swap loop over Zephyr's `atomic_t`.
Zephyr supplies that on every core it supports, with the core's own atomic
instructions where it has them and under a lock where it does not, so the
counter does not depend on what the compiler can generate for the core.

## A thread in user mode logs through a channel

With `CONFIG_USERSPACE`, a thread in user mode holds none of the logger's
memory and cannot call it. The
[channel](../../api/SolidSyslogZephyrChannel_8h.md) fills the
[Channel](../../api/structSolidSyslogChannel.md) role with a system call the
module declares. The thread logs with
[`SolidSyslogChannel_Log`](../../api/SolidSyslogChannel_8h.md), and the logger
makes the record in supervisor mode during the call, on the calling thread.
The record carries the channel's APP-NAME and PROCID, and the logger's
TIMESTAMP, HOSTNAME and structured data. A `sequenceId` in that structured
data counts these records with the logger's own.

- **Create and destroy a channel in supervisor mode.** A thread that will log
  through one is given it before it drops to user mode.
- **The channels live in `SolidSyslogZephyrChannelPartition`.** Add it to each
  memory domain whose threads log through one. Those threads can write to it,
  so the system call trusts nothing in it: the logger a channel reaches is
  held in supervisor memory. Threads that share the partition can use and
  alter each other's channels.
- **The APP-NAME and PROCID callbacks run in user mode**, on the calling
  thread, so each and its context must be memory that thread can read.
- **The system call copies the request before it reads it**, and checks that
  the caller can read each text the request names. A request that fails
  either check causes a kernel oops. Zephyr's own fatal error handler halts the system
  on one, and where yours returns, Zephyr ends the thread and the logger
  carries on. What the texts say is not checked.
- **The checks use `K_OOPS`, `K_SYSCALL_MEMORY_READ` and
  `k_usermode_from_copy`**, which Zephyr documents for a system call's
  verification function. Zephyr classes them as
  [internal API](https://docs.zephyrproject.org/latest/glossary.html#term-internal-API):
  for code that extends Zephyr, and mostly kept stable, with fewer guarantees
  than its public API. A Zephyr release can change them.
- **The record is made on the calling thread's privileged stack**, whose size
  is `CONFIG_PRIVILEGED_STACK_SIZE`. A logger that formats on the stack needs
  room there for a message of `SOLIDSYSLOG_MAX_MESSAGE_SIZE`; one given a
  [shared scratch](../../api/SolidSyslogSharedScratch_8h.md) does not.
- **The logger's callbacks and your error handler run in supervisor mode**, on
  the calling thread, for a record a channel asks for.
- **Nothing limits how often a thread logs.** A thread that floods the logger
  fills its buffer, and what the buffer discards shows at the collector as a
  gap in `sequenceId`.

In a build without `CONFIG_USERSPACE` the system call is a direct call and
the partition does not exist. The channel still builds, and code written to
log through one logs the same way.

## Uptime is the kernel's own count

The uptime callback divides `k_uptime_get` down to hundredths of a second.
Zephyr counts uptime in 64 bits, so the answer wraps only where the sysUpTime
field itself does, after 2^32 hundredths, and it is as fine as your system
clock's tick.

## The clock gives no time until something sets it

The clock callback reads Zephyr's realtime clock, `SYS_CLOCK_REALTIME`, and
gives the time in UTC. Zephyr keeps that clock as its uptime plus an offset,
and the offset is zero until something calls `sys_clock_settime`: your
application, from a hardware clock, an SNTP answer or by hand, or Zephyr's
network start-up where `CONFIG_NET_CONFIG_CLOCK_SNTP_INIT` is on. While the
offset is zero the callback gives no timestamp, and the record carries the
RFC 5424 NILVALUE in place of a date counted from 1970.

## The hostname is the one your build names

The hostname callback writes the name `net_hostname_get` answers, which is
`CONFIG_NET_HOSTNAME` with whatever `CONFIG_NET_HOSTNAME_UNIQUE` adds to it,
or the name your application last set. The callback needs
`CONFIG_NET_HOSTNAME_ENABLE`, without which Zephyr has no name of yours to
give.

## A numeric host needs no DNS server

The resolver hands the host to `zsock_getaddrinfo` and asks for an address in
either family. Zephyr resolves a numeric host, IPv4 or IPv6, by itself, with
no DNS resolver built in. Where Zephyr's own network stack serves the socket,
a name is passed to Zephyr's DNS resolver, which needs `DNS_RESOLVER` and a
server to ask, and that is the path CI exercises under QEMU. On
[`native_sim`](#native_sim) the host resolves it.

The thread that calls `SolidSyslog_Service` waits for the answer. Zephyr gives
up on a server that does not answer after `CONFIG_NET_SOCKETS_DNS_TIMEOUT`,
two seconds unless you change it and never less than one, and the sender asks
again on its next pass. A name asked for in both families can wait twice:
Zephyr asks for an IPv4 address and then, unless that timed out, for an IPv6
one.

Zephyr takes the lookup's answer from the kernel heap, and the resolver gives
it back before it returns. Zephyr sizes the heap for one lookup by itself
unless you set `HEAP_MEM_POOL_IGNORE_MIN`.

## A datagram send does not wait on the socket

The datagram sends with `ZSOCK_MSG_DONTWAIT`, so `CONFIG_NET_SOCKET_MAX_SEND_WAIT`
does not apply to it. One wait remains, inside Zephyr: when it has no packet
buffer free it waits up to a second for one before it refuses the send, and
nothing in your configuration changes that figure. The thread that calls
`SolidSyslog_Service` waits with it.

A refused send costs no record. The logger keeps it and offers it again on
the next pass, and the sender reports the first of a run of failures as
`SOLIDSYSLOG_CAT_SENDER_DELIVERY_FAILED`.

## A connect is bounded by the stream

The stream takes a non-blocking socket, and gives back one Zephyr will not
make non-blocking rather than proceed with it. Its connect waits no longer
than the deadline its config supplies, or `SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS`
where the config supplies none, so `CONFIG_NET_SOCKETS_CONNECT_TIMEOUT` does
not apply to it. The thread that calls `SolidSyslog_Service` waits that long
on each attempt while the collector does not answer. A collector that refuses
the connection ends the wait at once.

## TLS is a socket type

A stream whose config carries a TLS block takes a Zephyr TLS socket in place
of a TCP one. Zephyr runs the handshake inside the connect and holds the
credentials. You register the trust anchors, and a client certificate and key
for mutual TLS, with `tls_credential_add`, and give the stream the security
tags they are under. Key material never reaches the library.

The stream asks Zephyr for a minimum of TLS 1.2. Zephyr negotiates TLS 1.3
where your build has it. Protocol versions above that floor, ciphersuites,
curves and credential formats are your build's, in Kconfig.

The peer is authorised by a trust anchor, by a certificate fingerprint, or by
both, and a stream with both requires both. At each Open the stream asks
Zephyr whether any of its tags holds a certificate authority's certificate:

- **Where one does, Zephyr verifies the peer.** The stream requires
  verification, and with fingerprints it also refuses a peer whose certificate
  matches none of them.
- **Where none does and the stream has fingerprints, the stream verifies the
  peer.** Zephyr refuses a required verification that has no trust anchor, so
  the stream asks for an optional one and refuses the peer itself, from the
  certificate verification callback: for a certificate that matches no
  fingerprint, for one outside its validity period, and for one that is not
  for the declared name. A connection made without the callback passing the
  peer is closed.
- **Where none does and the stream has no fingerprints, it does not connect.**

Fingerprints are given to `SolidSyslogZephyrStream_CreatePinned`, which is
built only with `CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION`, so a
build without it cannot give a stream any. They are hashed through PSA Crypto: `PSA_WANT_ALG_SHA_256`, and
`PSA_WANT_ALG_SHA_1` for a `sha-1` fingerprint.

Zephyr drives the session and the stream only configures it, so the stream
meets fewer of the [TLS obligations](../../tls.md) than one that drives a TLS
library. What differs:

- **A TLS stream with neither tags nor fingerprints is refused at Create**,
  and the stream falls back to the Null object. So is one with
  `SEC_TAG_TLS_INVALID` among its tags, one whose fingerprint count has no
  list behind it or whose list has a NULL entry, and fingerprints given with
  no TLS block.
- **Whether a trust anchor is registered is known only with the peer
  inspection.** Without it the stream always requires Zephyr to verify, and
  tags that hold no trust anchor are not told apart from an untrusted peer:
  Zephyr refuses the handshake.
- **The peer name is fixed at Create as declared, undeclared or opted out.**
  The name itself is read at each Open. A stream that declares none says so
  once, at Create. Whether the name is also sent as the server name indication
  is your build's `CONFIG_MBEDTLS_SSL_SERVER_NAME_INDICATION`.
- **Credentials are Zephyr's to hold.** Zephyr reads what is registered under
  the tags at each connection, so a credential you replace applies at the next
  one, and moving the block's `Version` makes that the next record. The stream
  does not say when a connection has finished with them: they stay registered
  until you delete them.
- **A client credential that will not be presented is not reported.** A
  certificate registered without its key is not presented, and the connection
  is made as server-authenticated TLS.
- **No cipher policy.** The stream passes none, so the suites are those your
  build enables.
- **The handshake is not bounded by the stream.** Zephyr makes the socket
  blocking for the connect, which waits up to
  `CONFIG_NET_SOCKETS_CONNECT_TIMEOUT` for the connection and then up to
  `CONFIG_NET_SOCKETS_TLS_CONNECT_TIMEOUT` for the handshake. The stream's
  connect deadline does not apply. The thread that calls `SolidSyslog_Service`
  waits that long on each attempt while the collector does not answer. A
  connection that is not answered is reported as a plain stream's is, and a
  handshake that runs out of time as `HANDSHAKE_TIMEOUT`.
- **Why a peer was refused is known only with
  `CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION`.** With it the stream
  registers a certificate verification callback and names the refusal in the
  contract's order: a fingerprint that matched nothing or could not be
  computed, then untrusted, then expired or not yet valid, then wrongly named.
  Without it every refusal is `HANDSHAKE_REJECTED`. The peer is verified
  either way.
- **Renegotiation is your build's.** The stream sets nothing. A build
  configured through Zephyr's Kconfig has a TLS library without renegotiation,
  and does not refuse a TLS 1.2 peer that does not acknowledge secure
  renegotiation.

The stream never turns on Zephyr's session cache, so it does not resume a
session, and it sends no early data, which needs one. Closing the socket sends
the TLS close notification.

A handshake's random numbers are your TLS provider's, as the AES-256-GCM
policy's nonces are.

## A stream send waits for room, within a bound

The stream hands each send to `zsock_send_all`, which sends all of it or says
why not. Where the send window has no room, because the collector has not yet
acknowledged what went before, Zephyr waits for room and carries on. Each send
waits for room no longer than the deadline that bounds the connect, so one
deadline says how long the stream may wait on the collector. The thread that
calls `SolidSyslog_Service` waits with it. Zephyr sizes the window from its
transmit buffers unless `CONFIG_NET_TCP_MAX_SEND_WINDOW_SIZE` states it, so a
burst of records can fill it while the acknowledgements are on their way.

A send that finds no room in that time, or that Zephyr refuses for any other
reason, is taken as a dead connection: the stream closes itself, the sender
reconnects on its next pass, and the record is offered again. Want of a packet
buffer is such a refusal. Before Zephyr makes it, it waits for a buffer for
the time `CONFIG_NET_TCP_PKT_ALLOC_TIMEOUT` sets. The deadline does not bound
that wait, which comes on top of it.

## A send after the collector closes is refused

Zephyr's TCP does not keep a connection half open. When the collector closes
its end, Zephyr closes its own, and refuses a send after that. The refusal
reaches the stream as any other does, so the record is kept and offered again
on the next connection, and the stream makes no check of its own before a
send. A collector that closes while a record is on its way to it can still
cost that record: syslog over TCP has no acknowledgement to say it arrived.

This is Zephyr's own TCP stack. A build that offloads its sockets to a driver
has that driver's behaviour, which CI does not exercise.

## Keepalive is your build's choice

The stream turns coalescing off on its connection, and turns keepalive on
where your build has `CONFIG_NET_TCP_KEEPALIVE`. Building the stream turns
that symbol on, unless your configuration turns it off. The stream sets the
idle period, the probe interval and the probe count from the
`SOLIDSYSLOG_TCP_KEEPALIVE_*` tunables, for this connection and no other,
because Zephyr's own defaults leave an idle connection unprobed for two hours.
A collector that vanishes while the connection is idle is then found by the
probes, and a record sent once they have given up is refused rather than lost.

A build without `CONFIG_NET_TCP_KEEPALIVE` has no keepalive, and the stream
reports nothing about it: it is asked for nothing more. Such a build learns
that a collector has vanished only by sending to it. Zephyr takes those
records and retransmits them until `CONFIG_NET_TCP_RETRY_COUNT` is spent, and
what it took in that time is lost.

## A file is a path under your mount

The file calls Zephyr's filesystem layer, `fs_open` and its companions, and
so works over whichever filesystem is mounted where its path points. You
mount it and keep ownership of it. CI exercises the filesystem
`CONFIG_FILE_SYSTEM_LITTLEFS` builds, on a disk.

What the file needs of the mount:

- It is mounted before the store is first used and stays mounted while the
  store exists.
- It is writable. Zephyr refuses to open a file for writing on a mount made
  with `FS_MOUNT_FLAG_READ_ONLY`.
- Every path the file is given is absolute and starts with the mount point,
  as `fs_open` takes it. The file adds nothing to a path, so the mount point
  is part of the path prefix you give the block device.
- The filesystem has one of its open files free for each file you create:
  `CONFIG_FS_LITTLEFS_NUM_FILES` or `CONFIG_FS_FATFS_NUM_FILES`.

A write is followed by `fs_sync` and answers true only once both have
succeeded, so a record the store counts as stored is on the media. The file
stays open between writes.

Zephyr has no call for the length of an open file. The file seeks to the end
and reads the position, which moves the position; the store seeks before each
transfer, as the File contract requires.

Asking whether a path exists puts a `struct fs_dirent` on the calling
thread's stack, which holds a name of `MAX_FILE_NAME` characters: 255 where
`CONFIG_FILE_SYSTEM_LITTLEFS` is on, and up to that with FAT long file names.
Allow for it on every thread that reaches the store.

## A NOR flash is a partition of the flash map

The NOR flash is the flash beneath a
[NorFlashBlockDevice](../../api/SolidSyslogNorFlashBlockDevice_8h.md), for a
store kept on a flash with no filesystem. It opens one partition of Zephyr's
flash map and reads, writes and erases it through the flash map, so it works
over whichever flash driver the partition's device has. The partition is the
store's alone.

A block is one page of the layout the device's driver reports, and the
partition holds as many blocks as it has pages. Under Zephyr's SPI NOR driver
the page is the size `CONFIG_SPI_NOR_FLASH_LAYOUT_PAGE_SIZE` gives.

Create asks the driver what the device is and refuses one that is not a NOR
flash as the block device needs it, or a partition that is not whole pages of
one size.
[`SolidSyslogZephyrNorFlash_Create`](../../api/SolidSyslogZephyrNorFlash_8h.md)
lists what it refuses.

The [NorFlash](../../api/structSolidSyslogNorFlash.md) role requires of a flash
what a Zephyr driver does not say of itself, so these are yours to confirm of
the driver and the part:

- **A programmed byte can be programmed again before its block is erased.**
  The block device marks a record sent, and moves a block from one state to
  the next, by clearing further bits in place.
- **Every call returns in bounded time.** The flash puts no limit of its own
  on a call: it takes as long as the driver does. Zephyr's SPI NOR driver
  waits for a part that is busy for as long as the part says so, with no
  limit, so a part that never becomes ready holds the thread that made the
  call.

## A stored record is sealed under a key PSA holds

The two keyed policies seal and open through PSA Crypto, so they work over
whichever provider your build selects, and need no TLS library from this
library. [At-rest cryptography](../../security/at-rest-cryptography.md) has
the record format, which is the one every keyed policy writes.

Each policy takes the id of a key you imported or provisioned, and nothing
else. The key never leaves PSA, and the policy never reads its attributes, so
what the key permits is yours to set:

| Policy | Key type | Algorithm | Usage |
|---|---|---|---|
| HMAC-SHA256 | `PSA_KEY_TYPE_HMAC` | `PSA_ALG_HMAC(PSA_ALG_SHA_256)` | `PSA_KEY_USAGE_SIGN_MESSAGE` and `PSA_KEY_USAGE_VERIFY_MESSAGE` |
| AES-256-GCM | `PSA_KEY_TYPE_AES`, 256 bits | `PSA_ALG_GCM` | `PSA_KEY_USAGE_ENCRYPT` and `PSA_KEY_USAGE_DECRYPT` |

The policies never call `psa_crypto_init`. Where your provider is the one
`CONFIG_PSA_CRYPTO_PROVIDER_MBEDTLS` builds, Zephyr calls it before `main`
unless you turn `CONFIG_MBEDTLS_INIT` off. With any other provider, or with
that symbol off, call it yourself before the first record is stored. That
holds for Zephyr 4.4.0 and 4.5.0.

The AES-256-GCM policy draws a 12-byte nonce for each record with
`psa_generate_random`, so the nonce is as random as your provider's generator.
It encrypts and decrypts with PSA's single-call AEAD functions and gives them
separate input and output buffers, because a provider need not accept one
buffer for both. Each policy therefore keeps a buffer of
`SOLIDSYSLOG_MAX_MESSAGE_SIZE` and sixteen bytes, in static memory and not on
a stack.

The HMAC-SHA256 policy has PSA compute the tag on a seal and verify it on an
open, so the comparison is PSA's.

## native_sim

The pack builds for `native_sim/native/64`, Zephyr's board that makes the
application a program of the machine it is built on, against that machine's C
library. CI builds the Kconfig-wired logger for it and runs it against a
collector: over UDP, TCP, TLS and mutual TLS, with a sealed store in files and
an encrypted one directly on a flash partition. The 32-bit `native_sim` is not
built or tested.

What differs there is Zephyr's, and follows from the board:

- **The network is the host's.** CI runs over `native_sim`'s offloaded
  sockets, which pass each socket call to the host. Its TAP interface is not
  tested.
- **The host resolves a name.** A lookup goes to the host's resolver, so a
  name needs no `CONFIG_DNS_RESOLVER`.
- **An offloaded socket reports no MTU.** `MaxPayload` answers as
  [Limits](#limits) says it does where Zephyr reports none.
- **There is no user mode.** `native_sim` does not offer `CONFIG_USERSPACE`,
  so every thread is in supervisor mode and a channel logs with a plain call.
- **The flash is Zephyr's simulator**, which needs telling that a programmed
  byte can be programmed again.

[Running on native_sim](setup.md#running-on-native_sim) has the configuration.

## Beside Zephyr's own log backend

Zephyr ships a log backend, `CONFIG_LOG_BACKEND_NET`, which sends what an
application writes through Zephyr's logging macros to a collector as RFC 5424
syslog. SolidSyslog is a separate client with an API of its own: a record
logged through `SolidSyslog_Log` does not pass through Zephyr's logging
subsystem, and a Zephyr log message does not pass through SolidSyslog. The two
can run in one image.

## IPv4 and IPv6

The pack's classes reach a collector over whichever families your build has:
`NET_IPV4`, `NET_IPV6`, or both. The wiring is the same for each, and nothing
in it names a family. The resolver stores the address Zephyr answers with, and
the datagram and the stream each take a socket in that address's family.

- **A name is asked for only in a family the device has an address in**, a
  preferred global one. With an address in both, or in neither, the order is
  Zephyr's, and the first answer is used first. An address given as the host
  is taken as written.
- **Over TCP and TLS a collector that does not answer at one address is tried
  at its next.** Each send tries one address, so it is the send after a failed
  connection that reaches the next, and the sender stays with the address
  that answered. The next is found from the address just tried, so a name
  server that gives its answers in a different order each time does not lead
  back to the same one. Over UDP the first address alone is used.
- **A link-local collector cannot be named with a zone.** Zephyr's parser
  takes none, so `fe80::1%eth0` does not resolve.
- **An address in a family the build does not have fails as a name does.**
  Zephyr does not recognise it as an address.
- **A socket that cannot be taken is a failed send, not a failed open.** The
  datagram takes its socket at the first send, in the family of the
  destination, because the sender opens it before it has resolved one. The
  next send tries again.

## Limits

Over IPv4 `MaxPayload` answers the limit you state through the datagram
config's payload-limit callback. Where you state none it answers the MTU
Zephyr reports for the socket, less the IPv4 and UDP headers, and
`SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT` where Zephyr reports none. The datagram
connects its socket to the destination on the first send so that Zephyr can
report one. A connect Zephyr refuses does not stop the send, and is tried
again on the next.

Over IPv6 it answers the MTU Zephyr reports for the socket, less the IPv6 and
UDP headers, and 1180 bytes where Zephyr reports none, which is the size RFC
5426 section 3.2 gives as safe on any IPv6 path. The limit you state is an
IPv4 payload, and a datagram sending over IPv6 does not read it.

While the socket is not connected Zephyr has no MTU to report, and the
datagram does not answer the tunable or the 1180 bytes in its place: it
reports no limit. Unless you have stated one that applies, a send that fails
then is a failed send and nothing more, and the record is kept whole and
offered again on the next servicing pass. A send Zephyr refuses for size is
the exception, so that the record can still be trimmed: for that one the
datagram answers as it does for a connected socket Zephyr reports no MTU for.

Zephyr reports the MTU of the interface it sends from. With `NET_IPV4_PMTU`,
or `NET_IPV6_PMTU` for an IPv6 destination, it reports the path MTU it has
discovered for the destination, once it has one. It does not refuse a
datagram for exceeding a discovered path MTU, so that figure is what a record
is trimmed to once a send of it has been refused or has failed, and nothing
more.

Zephyr refuses a datagram longer than the interface carries, unless your
build fragments the family it is sent in. It answers `ENOMEM` for one, and
`EMSGSIZE` on a socket set not to fragment, and the datagram reports either
as oversize. The sender retries the record trimmed to the payload limit. A
limit stated above what the interface carries defeats that: the trimmed
record is refused again, so the sender discards it and reports the loss.

While Zephyr resolves the link address of a next hop it holds the datagrams
sent to it, and `zsock_sendto` has already answered success for each. Over
IPv4 it asks once, and if no answer comes within two seconds it drops what it
held with nothing reported. Over IPv6 it drops the oldest datagram it holds
each time a solicitation goes unanswered for `CONFIG_NET_IPV6_NS_TIMEOUT`, one
second unless you change it, and asks again for the next. Records sent to a
next hop that does not answer are lost that way; one that answers in that time
costs none. The datagram does not check the cache itself.

A build with two or more transmit traffic classes, or with one and
`CONFIG_NET_TC_TX_SKIP_FOR_HIGH_PRIO`, has a second such loss. Each class
queues a share of Zephyr's transmit packets, and a datagram sent without
waiting to a class whose queue is full is dropped, again with `zsock_sendto`
answering success. Zephyr's defaults set neither, and a build without them
cannot lose a datagram this way.

Where the meta element is in use, either loss shows at the collector as a gap
in its sequenceId.

## When it does not work

Install a handler before you start, and expect several answers rather than
one. [Error severity](../../error-severity.md) covers what each level means.

- **A name Zephyr cannot resolve raises nothing.** The resolve fails and
  reports no event. What you see is the delivery failure the sender raises
  once records stop getting through.
- **A lookup Zephyr refuses for its address family raises `ERROR`**, as do
  answers that hold neither an IPv4 nor an IPv6 address. The destination
  cannot be served as asked, and retrying will not change that.
- **A connect that fails raises one event per run of the same failure**,
  `ERROR` where this device could not obtain or start the connection and
  `WARNING` where the collector answered with something other than a
  connection, or did not answer inside the deadline. The detail code names
  which step gave up, and the event carries Zephyr's errno where the step left
  one. A run ends when a connect succeeds, and a different step giving up in
  the same run is reported too.
- **A TLS setting Zephyr will not take raises `ERROR`** from
  `SolidSyslogZephyrStreamTlsErrorSource`, and that Open fails. A tag with
  nothing registered under it is such a case. The event carries Zephyr's
  errno.
- **A stream with neither a trust anchor nor fingerprints raises `ERROR`** from
  the same source, in the category `SOLIDSYSLOG_CAT_BAD_CONFIG`, as
  `NO_PEER_AUTHORISATION`, and that Open fails without connecting. A
  fingerprint that is not well formed does the same, as
  `FINGERPRINT_MALFORMED`. A `sha-1` fingerprint raises `WARNING` at each
  Open, as `FINGERPRINT_SHA1`, and the connection is made.
- **A handshake Zephyr abandons raises `ERROR`** from the same source, in the
  category `SOLIDSYSLOG_CAT_TLS_STREAM_HANDSHAKE_FAILED`, once per run of the
  same detail. A collector that refuses the device's own credential is
  reported as `HANDSHAKE_REJECTED`. A handshake that runs out of time raises
  `WARNING`, as `HANDSHAKE_TIMEOUT`.
- **A socket option Zephyr declines raises `WARNING`**, once per connection
  attempt however many were declined. The connection carries records. A build
  without `CONFIG_NET_TCP_KEEPALIVE` is not such a case, and raises nothing.
- **A second Open of a datagram or a stream that is already open is refused
  and reported.** The socket it holds is left as it was.
- **Logging through a channel from user mode raises nothing on the caller's
  side.** A NULL channel or message is ignored, because the error handler is
  not the caller's to reach. A request the kernel refuses is an oops, as
  [the channel's section](#a-thread-in-user-mode-logs-through-a-channel)
  says.
- **A file operation Zephyr refuses raises `ERROR`**, in the category
  `SOLIDSYSLOG_CAT_FILE_IO_FAILED`. The detail code names the step, which is
  the open, read, write, sync, seek, size, truncate or close, and the event
  carries Zephyr's negative errno. A write Zephyr took only part of is
  reported with no errno behind it. The store decides what the failure costs.
- **A read that comes up short raises nothing**, and fails. The store judges
  it. A path that does not exist, and a delete Zephyr refuses, raise nothing
  either: each answers false.
- **A close that fails leaves the file closed** as far as the library is
  concerned, reported once, and the file opens again afterwards.
- **A flash operation Zephyr refuses raises `ERROR`**, in the category
  `SOLIDSYSLOG_CAT_NOR_FLASH_IO_FAILED`. The detail code names the read, the
  program or the erase, and the event carries Zephyr's negative errno. The
  block device decides what the failure costs. A flash device that is not
  ready when the flash is created is reported the same way, and the flash is
  the Null one.
- **A key PSA does not hold raises `ERROR`**, in the category
  `SOLIDSYSLOG_CAT_SECURITY_POLICY_KEY_UNAVAILABLE`, when PSA answers
  `PSA_ERROR_INVALID_HANDLE`. A record offered for sealing meanwhile is not
  stored, and a stored record waits, with those behind it, until the key is
  there.
- **Any other refusal by PSA raises `ERROR`**, as
  `SOLIDSYSLOG_CAT_SECURITY_POLICY_SEAL_FAILED` or
  `SOLIDSYSLOG_CAT_SECURITY_POLICY_OPEN_FAILED`. A key whose attributes do not
  permit the operation is such a refusal, and so is a PSA that was never
  started. The event carries PSA's status. A policy reports the first fault of
  a run, and the next record it seals, opens or rejects ends the run.
- **A record PSA finds altered raises nothing from the policy.** The store
  steps past it and reports the loss.
- **A `CRITICAL` at create time** means a pool ran out, a policy was given
  no key id, a NOR flash was given a partition it cannot be over, a buffer was
  given no buffer to wrap or no semaphore, or a channel was given no logger. A
  mutex, buffer, resolver, datagram, stream, file, NOR flash or policy then
  falls back to its Null object: the mutex guards nothing, the buffer keeps no
  record, nothing is resolved or sent, no file opens, the flash reads,
  programs and erases nothing and has no blocks, and the store keeps its
  records unsealed and in clear. A channel falls back to one that carries
  nothing.
  An atomic counter falls back to one that always answers 1, and an address to
  a shared slot. Raise the pool size that reported it, or supply what was missing.
