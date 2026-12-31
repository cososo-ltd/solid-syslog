# Posix

`Platform/Posix/` is the pack for Linux. It wraps the POSIX APIs - BSD
sockets, pthreads, `clock_gettime`, stdio, Unix-domain sockets
([POSIX.1-2017 specification](https://pubs.opengroup.org/onlinepubs/9699919799/)) -
as Linux provides them, with the Linux facilities the requirements below name.

Fills the Resolver, Datagram, Stream, File, Mutex and Channel
[roles](../../roles/index.md), plus the clock / hostname / process-id / sleep / sysUpTime
callbacks.

## What it ships

## Requirements

Linux. The pack is written for Linux and tested on it, and is not offered for
POSIX systems in general. It uses `CLOCK_BOOTTIME`, `IP_MTU`,
`IP_MTU_DISCOVER`, `IPV6_MTU`, `IPV6_MTU_DISCOVER` and `TCP_USER_TIMEOUT`,
which POSIX does not define, and in
places it relies on what Linux does where POSIX leaves the behaviour open. It
may serve as a model for a port to another POSIX system. The pack is tested with GNU 14.2.0 and Clang 19.1.7 in CI.
<!-- tested-with: GNU 14.2.0 -->
<!-- tested-with: Clang 19.1.7 -->

## Security behaviour and obligations

### The transport carries syslog in clear

Neither the datagram nor the TCP stream provides confidentiality, integrity or
peer authentication. Anything on the path can read and alter the records. TLS is
a separate role filled by a different platform - the
[capability matrix](../index.md) shows which - layered over this
stream rather than replacing it.

### An over-large record is trimmed to the path, not lost

Once the socket is connected the datagram asks the kernel for the path MTU and
reports what is left after the UDP header and the IP header of the
destination's family. Where the kernel does not answer for a connected socket it
reports 480 octets on an IPv4 path and 1180 on an IPv6 one. Those are the sizes
RFC 5426 section 3.2 calls the safest assumption for each family, and the
conservative answer the [Datagram](../../api/structSolidSyslogDatagram.md)
contract asks for.

Until the socket is connected the datagram reports no limit. A send that fails
before then, because the socket could not be taken or connected, is a failed
send and nothing more: the record is kept whole and offered again on the next
servicing pass.

A send that exceeds the path is reported as oversize rather than as a failure, so
the sender trims the record to the payload just reported - on a UTF-8 codepoint
boundary - and sends it again. A record longer than the path therefore arrives
truncated rather than being dropped, and the truncation is visible to the
collector as a short message rather than as a gap.

### The collector may be on an IPv4 or an IPv6 network

The resolver answers in either address family, and the datagram and the TCP
stream send to whichever it answered in. The host an endpoint gives may
therefore be a name, an IPv4 address or an IPv6 one.

- **The first address the lookup returns is used first**, in whichever family
  it is. Which families a name is looked up in, and the order of the answers,
  are the system's. An address given as the host is taken as written.
- **Over TCP and TLS a collector that does not answer at one address is tried
  at its next.** Each send tries one address, so it is the send after a failed
  connection that reaches the next, and the sender stays with the address
  that answered. The next is found from the address just tried, so a name
  server that gives its answers in a different order each time does not lead
  back to the same one. Over UDP the first address alone is used.
- **A relay on the device itself is better named by its address.** Where the
  system gives `localhost` an address in each family, as Linux distributions
  do, `::1` is commonly the first. A relay listening on `127.0.0.1` alone then
  receives nothing sent to that name over UDP, and over TCP or TLS is reached
  only after a first connection that fails and is reported.
- **A link-local collector is named with its zone**, `fe80::1%eth0`, and the
  scope travels with the address.
- **A socket that cannot be taken is a failed send, not a failed open.** The
  datagram takes its socket at the first send, in the family of the
  destination, because the sender opens it before it has resolved one. The
  next send tries again.

### The store file is owner-only; its directory is yours

Files are created readable and writable by the owning user alone. That protects
the file, not the path to it: the ownership and permissions of the directory you
place the store in, and whether another process on the device runs as the same
user, are yours to set and to verify.

### Host identity is only as good as the operating system's

The host name is what `gethostname` reports and the process id is `getpid`. They
identify the record's origin exactly as far as the OS can be trusted to report
it, and the library performs no independent check.

### A written record is the kernel's, not the disk's

The file layer writes and returns; nothing calls `fsync`. A record the store
believes is stored survives the process exiting and may not survive the machine
losing power, so durability is a property of the filesystem and volume you point
the store at.

### A failed file call is reported, with its errno

Each call the file makes on an open file, and the open itself, is reported
under the file's own error source when it fails, as
[`SOLIDSYSLOG_CAT_FILE_IO_FAILED`](../../api/SolidSyslogFileCategories_8h.md)
with a code naming the call: open, read, write, seek, size, truncate or close.
Nothing here syncs, so the sync and commit codes are never raised. Where the
call set `errno`, the event's `NativeCode` carries it. A short `write` sets no
`errno`, so `HasNativeCode` is clear on its event. A short read is not a
failure and raises nothing: the store judges it for itself. Nor is a path that
is not there when the file is only asked whether it exists.
[Error severity](../../error-severity.md) gives the level of each.

### A failed connect is reported, with its errno

Each step of a TCP connect that fails is reported, once per run of the same step,
under the stream's own error source, with the detail naming the step, as
[`SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED`](../../api/SolidSyslogStreamCategories_8h.md).
Where the kernel left an `errno` - from `socket`, `fcntl`, `connect` or
`select`, the pending `SO_ERROR` of a socket the wait ended on unconnected,
or the `errno` of the `getsockopt` that could not read it - the event's
`NativeCode` carries it. The connect budget expiring leaves none, nor does a
socket `select` flags in its exception set with no pending error.

### A collector that closes the connection costs no record

A send first peeks at the socket to learn whether the peer has closed its end,
as the [Stream](../../api/structSolidSyslogStream.md) contract requires. A
socket stays writable after a peer closes, so without that check the kernel
would take a record nothing can deliver, and only the peer's reset would say so,
by which time the record has been reported as delivered. When the peek sees the
close, the send fails, the stream closes itself, and your store replays the
record on the next connection.

The peek sees only a close the kernel has already learned of: a peer that
closes while the record is being sent can still cost that record, because
syslog over TCP has no acknowledgement to say it arrived. Nor can it see past
bytes the peer sent that nothing has read: a close behind them goes unnoticed.
A syslog collector sends nothing back, so in practice nothing is queued when the
peek looks.

### A peer that dies silently is detected, and you size how long that takes

Keepalive probes begin after `SOLIDSYSLOG_TCP_KEEPALIVE_IDLE_SECONDS` of silence
and repeat at `SOLIDSYSLOG_TCP_KEEPALIVE_INTERVAL_SECONDS` until
`SOLIDSYSLOG_TCP_KEEPALIVE_PROBE_COUNT` go unanswered. A write the peer never
acknowledges, which probing does not cover, is bounded by a user timeout set to
the same window: the idle period plus the interval across every probe, 85 s at
the defaults. A silent peer is dropped one window after it last sent anything,
and an unacknowledged write one window after it was sent. Probing stops while a
write is outstanding, so a write that starts just before keepalive would have
given up restarts the count, and the worst case is just under two windows.
Until the connection drops, sends into it are accepted by the kernel and
reported as delivered, so the records inside that time are released by
store-and-forward and lost with the connection. A shorter idle period or
interval costs probe traffic on an idle link; a lower probe count costs
tolerance of a lost probe on a lossy one.

### A second process logs through a channel

A process that does not hold the logger logs through a
[channel](../../api/SolidSyslogPosixChannel_8h.md), which fills the
[Channel](../../api/structSolidSyslogChannel.md) role with a Unix-domain
datagram socket. Each event crosses as one datagram to the process that holds
the logger, where a
[receiver](../../api/SolidSyslogPosixChannelReceiver_8h.md) makes the record
with the logger's TIMESTAMP, HOSTNAME and structured data. A `sequenceId` in
that structured data counts these records with the logger's own.

- **Who may log is who may write to the socket's file.** The receiver creates
  the file with the mode you give it, and the file never exists with a wider
  one. The directory the path is in, and who else runs as the file's owner,
  are yours to set and to verify.
- **APP-NAME and PROCID are the caller's claim.** The channel's callbacks
  write them in the calling process, and the receiver records what arrives.
  Nothing attests them, so a process allowed to log can name itself as any
  other.
- **A request is checked for shape, not for content.** The receiver refuses a
  datagram it cannot rebuild a request from, and reports it as
  [`SOLIDSYSLOG_CAT_CHANNEL_REQUEST_REFUSED`](../../api/SolidSyslogChannelCategories_8h.md),
  once per run of them. What the texts say is not checked.
- **A send never waits, and a request that cannot be sent is dropped.** That
  is the case while no receiver is bound to the path, and while the socket's
  queue is full because the receiver is not being serviced as fast as callers
  log. Nothing is raised in the calling process for it, and the record does
  not take a `sequenceId`, so the collector sees no gap.
- **Dropped requests are counted, and the count is reported where the logger
  is.** The channel counts the requests it could not send, and the count goes
  with the next one it does. The receiver reports it as
  [`SOLIDSYSLOG_CAT_CHANNEL_REQUESTS_LOST`](../../api/SolidSyslogChannelCategories_8h.md),
  with the count as the event's native code, before it makes that request's
  record. A caller that ends, or sends nothing more, before a request gets
  through leaves its losses unreported. The count is the caller's word, as
  its APP-NAME is.
- **A caller reaches a receiver that starts again.** Each request is addressed
  to the path as it is sent, so the calling process does nothing when the
  process that holds the logger restarts.
- **A receiver that starts on a path removes the socket file already there.**
  That clears the file a process that ended without destroying its receiver
  left behind. It also takes the path from a receiver still running, so give
  each logger a path of its own. The receiver that lost the path leaves the
  new file alone when it is destroyed. A path that holds anything but a
  socket, or that cannot be examined, is refused as bad configuration, and
  what it holds is left.
- **Both ends build the datagram on the calling thread's stack**: a message of
  `SOLIDSYSLOG_MAX_MESSAGE_SIZE` and a short header, in the caller as it logs
  and in the receiver as it is serviced.
- **A receiver that cannot be set up, or cannot read, says so.** A socket
  that cannot be opened, bound or given its mode is reported as
  [`SOLIDSYSLOG_CAT_CHANNEL_BACKEND_FAILED`](../../api/SolidSyslogChannelCategories_8h.md)
  with the `errno`, and Create returns a receiver that receives nothing. A
  failed read is reported under the same category, once per run of them.
  [Error severity](../../error-severity.md) gives the level of each.
- **Nothing limits how often a process logs.** One that floods the logger
  fills the socket's queue, where its own and other callers' requests are
  dropped, and then the logger's buffer.

The form a request takes on the socket is private to this pack and carries a
version. Build both processes from the same release of the library: a receiver
refuses a version it does not know.

### The blocking surface is bounded but not zero

The TCP stream's socket is non-blocking once open, so a send returns immediately
against a wedged peer. The initial connection is the bounded exception, and its
budget is a tunable. The UDP socket is left blocking: a datagram send is not
expected to wait, but nothing here bounds it if the kernel's send buffer fills.
Resolving a name is a synchronous `getaddrinfo` call that nothing here bounds
either: it returns when the system's resolver has answered or given up, and
the resolver is asked for an address in either family, not for an IPv4 one
alone. A deployment with a hard real-time deadline should drive delivery from a
service thread rather than the calling one.
