# Zephyr

`Platform/Zephyr/` wraps the Zephyr kernel and its sockets API
([Zephyr documentation](https://docs.zephyrproject.org/latest/)). A Zephyr
application takes it through the repository's Zephyr module, which compiles
each class your Kconfig selects in your own build, against your Zephyr
workspace and its configuration.

Fills the Mutex, AtomicCounter, Resolver and Datagram
[roles](../../roles/index.md), plus the address handle a transport reads back
to send and a sysUpTime callback. It ships no stream, no clock and no hostname
callback. The [capability matrix](../index.md) shows which platform fills what.

## What it ships

## What your build must enable

The pack is built and tested in CI against Zephyr 4.5.0. No other release is
tested.
<!-- tested-against: 4.5.0 -->

`CONFIG_SOLIDSYSLOG=y` builds Core. Each class of the pack has a symbol of its
own, which is on wherever what the class needs is on:

| Symbol | Builds | Needs |
|---|---|---|
| `CONFIG_SOLIDSYSLOG_ZEPHYR_MUTEX` | the mutex | nothing more |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_ATOMIC_COUNTER` | the atomic counter | nothing more |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_SYS_UP_TIME` | the uptime callback | nothing more |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_ADDRESS` | the address handle | `NET_IPV4` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_RESOLVER` | the resolver | the address handle and `NET_SOCKETS` |
| `CONFIG_SOLIDSYSLOG_ZEPHYR_DATAGRAM` | the UDP datagram | the address handle, `NET_SOCKETS` and `NET_UDP` |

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

## Uptime is the kernel's own count

The uptime callback divides `k_uptime_get` down to hundredths of a second.
Zephyr counts uptime in 64 bits, so the answer wraps only where the sysUpTime
field itself does, after 2^32 hundredths, and it is as fine as your system
clock's tick.

## A numeric host needs no DNS server

The resolver hands the host to `zsock_getaddrinfo` and asks for an IPv4
address. Zephyr resolves a numeric host by itself, with no DNS resolver built
in, and that is the path CI exercises. A name is passed to Zephyr's DNS
resolver, which needs `DNS_RESOLVER`.

Zephyr takes the lookup's answer from the kernel heap, and the resolver gives
it back before it returns. Zephyr sizes the heap for one lookup by itself
unless you set `HEAP_MEM_POOL_IGNORE_MIN`.

## A send can wait for the stack's buffers

The datagram leaves its socket as Zephyr makes it, which is blocking. A UDP
send has no peer to wait for, but Zephyr waits for one of its own packet
buffers when it has none free, for up to `CONFIG_NET_SOCKET_MAX_SEND_WAIT`
milliseconds, and then refuses the send. The thread that calls
`SolidSyslog_Service` waits with it, so size that setting to what the thread
can afford.

## Beside Zephyr's own log backend

Zephyr ships a log backend, `CONFIG_LOG_BACKEND_NET`, which sends what an
application writes through Zephyr's logging macros to a collector as RFC 5424
syslog. SolidSyslog is a separate client with an API of its own: a record
logged through `SolidSyslog_Log` does not pass through Zephyr's logging
subsystem, and a Zephyr log message does not pass through SolidSyslog. The two
can run in one image.

## Limits

The pack is IPv4. The resolver refuses an answer in any other family rather
than storing a destination the datagram cannot send to, and reports it.

The datagram does not read the path MTU from the stack. `MaxPayload` answers
the limit you state through its config's payload-limit callback, or
`SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT` where you state none. Reading it from the
stack is [#1362](https://github.com/cososo-ltd/solid-syslog/issues/1362).

Zephyr refuses a datagram longer than the interface carries, unless your
build fragments IPv4. It answers `ENOMEM` for one, and `EMSGSIZE` only on a
socket set not to fragment, so the datagram reports the refusal as a failure.
The sender reads a failed send of a record longer than the payload limit as
oversize, and retries it trimmed to that limit. A limit stated above what the
interface carries defeats that: the trimmed record is refused again, and the
sender discards it and reports the loss as
`SOLIDSYSLOG_CAT_SENDER_RECORDS_LOST`.

While Zephyr resolves the link address of a next hop it holds the datagrams
sent to it, and `zsock_sendto` has already answered success for each. It asks
once, and if no answer comes within two seconds it drops what it held with
nothing reported. Records sent to a next hop that does not answer, typically
the first after boot, are lost that way. The datagram does not check the
cache itself.

## When it does not work

Install a handler before you start, and expect several answers rather than
one. [Error severity](../../error-severity.md) covers what each level means.

- **A lookup that does not answer raises nothing.** A host Zephyr cannot
  resolve fails the resolve and reports no event. What you see is the delivery
  failure the sender raises once records stop getting through.
- **A lookup refused for its address family raises `ERROR`**, as does an
  answer in another family. The destination cannot be served as asked, and
  retrying will not change that.
- **A second Open of a datagram that is already open is refused and
  reported.** The socket it holds is left as it was.
- **A `CRITICAL` at create time** means a pool ran out. A mutex, resolver or
  datagram then falls back to its Null object: the mutex guards nothing, and
  nothing is resolved or sent. An atomic counter falls back to one that always
  answers 1, and an address to a shared slot. Raise the pool size that
  reported it.
