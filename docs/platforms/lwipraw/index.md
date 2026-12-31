# lwIP (Raw API)

`Platform/LwipRaw/` wraps the Raw API of lwIP
([lwIP documentation](https://www.nongnu.org/lwip/2_1_x/index.html)). Its `.c`
files compile against your `lwipopts.h`, so the adapter inherits your stack's
configuration.

Fills the Resolver, Datagram and Stream [roles](../../roles/index.md), plus the
address handle they share. A TLS platform layers over the TCP stream; the
[capability matrix](../index.md) shows which provide it.

## What it ships

## The marshal

Not a role: [`SolidSyslogLwipRaw_SetMarshal`](../../api/SolidSyslogLwipRawMarshal_8h.md)
is a process-global seam, not a component you wire into the config. Every lwIP call
the resolvers, the Datagram and the TcpStream make is routed through one marshal hop.

- `NO_SYS=1` - bare metal, one execution context. Do nothing; the default
  direct-call marshal is correct.
- `NO_SYS=0` - an RTOS tcpip thread
  ([lwIP multithreading documentation](https://www.nongnu.org/lwip/2_1_x/multithreading.html)).
  Call `SolidSyslogLwipRaw_SetMarshal(fn)` once at boot, before creating any
  adapter, passing a function that runs its callback on the core-owning thread.

The marshal must invoke its callback synchronously - the adapter reads results the
moment the hop returns. A `LOCK_TCPIP_CORE` / `UNLOCK_TCPIP_CORE` pair satisfies
that directly. Posting to lwIP's mailbox does not, in any of its forms:
`tcpip_callback_with_block` blocks until the message is accepted, not until the
callback runs, so a mailbox marshal has to wait for completion itself.

## Requirements

lwIP 2.1.0 or later: the TCP stream includes `lwip/tcpbase.h`, which that
release introduced. The pack is tested against 2.2.1 in CI.
<!-- tested-against: 2.2.1 -->

The source calls lwIP only - no direct OS calls. The TCP stream's synchronous
Open and the DNS resolver's bounded wait both need a sleep, injected as a
`SolidSyslogSleepFunction`. Create either without one, and it reports a
bad configuration and hands back the shared Null object, so no record is
delivered.

Your `lwipopts.h` must enable the features the adapter wraps:

| Setting | For |
|---|---|
| `LWIP_UDP=1` | the UDP datagram |
| `LWIP_TCP=1` | the TCP stream |
| `LWIP_DNS=1` | the DNS resolver only |
| `LWIP_IPV6=1` | a collector reached over IPv6; nothing in the pack needs it |

Also set `ARP_QUEUEING=1` and size `ARP_QUEUE_LEN` to the burst you log at
start-up - see [a burst to an unresolved next hop](#a-burst-to-an-unresolved-next-hop-is-held-up-to-a-bound)
below - and size `PBUF_POOL_SIZE` / `MEMP_NUM_TCP_PCB` / `MEMP_NUM_UDP_PCB` to
your instance counts.
`LWIP_TCP_KEEPALIVE=1` is worth setting but not required -
see [dead-peer detection](#dead-peer-detection-is-yours-to-size) below. `IP_FRAG`
decides what becomes of a record too large for the path - see
[what becomes of an over-large record](#what-becomes-of-an-over-large-record)
below.

## Security behaviour and obligations

### The transport carries syslog in clear

Neither the datagram nor the TCP stream provides confidentiality, integrity or
peer authentication. TLS is a separate role filled by a different platform - the
[capability matrix](../index.md) shows which - layered over this
stream rather than replacing it.

### The marshal is a correctness requirement, not a tuning knob

On a build with an lwIP thread (`NO_SYS=0`), every call this adapter makes must
reach the core-owning context, and it must do so synchronously because results
are read the moment the hop returns. An asynchronous marshal, or none at all,
corrupts lwIP's internal state rather than failing cleanly. Install it once at
boot, before any adapter is created.

### A failed connect is reported, with its err_t

Each step of a TCP connect that fails is reported, once per run of the same step,
under the stream's own error source, with the detail naming the step, as
[`SOLIDSYSLOG_CAT_STREAM_CONNECT_FAILED`](../../api/SolidSyslogStreamCategories_8h.md).
Where the stack gave an `err_t` - the one `tcp_connect` answered, or the one it
handed the connected or error callback that ended the attempt - the event's
`NativeCode` carries it. A peer that closed the attempt rather than refusing
it carries `ERR_CLSD`. A `tcp_new` that answers no pcb, and a connect budget
that expires with no answer from the peer, leave none.

### A burst to an unresolved next hop is held up to a bound

While lwIP resolves a next hop's link address it holds the datagrams sent to
it, and `udp_sendto` answers success for each one it takes into that queue;
it refuses only when it is out of memory. Without `ARP_QUEUEING` it
holds only the latest, so a burst sent before the reply arrives, such as the
records logged at start-up, loses all but its last record with nothing
reported. With `ARP_QUEUEING=1` it holds `ARP_QUEUE_LEN` of them, three by
default, and drops the oldest for each one beyond that. It re-sends the
request every `ARP_TMR_INTERVAL` (1 s) and gives up after `ARP_MAXPENDING`
(5) tries, dropping what it held. The datagram does not check the cache
itself; set `ARP_QUEUE_LEN` to the number of records you log before the
first reply can arrive, and remember that a collector that never answers
loses them whatever the depth. TCP does not have this loss: a connection
waits for resolution and retransmits its opening, so the first records after
boot are held by the stream rather than dropped by the stack.

Over IPv6 the holding is neighbour discovery's rather than ARP's, under
`LWIP_ND6_QUEUEING`, which is on by default where the stack has IPv6.

## What becomes of an over-large record

The datagram cannot tell an over-large datagram from any other send failure,
which the [Datagram](../../api/structSolidSyslogDatagram.md) contract permits,
and the stack exposes no path MTU, so `MaxPayload` answers for the family the
datagram last sent to. Over IPv4 that is the limit the integrator states
through the datagram config's payload-limit callback, or
`SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT` where none is stated. Over IPv6 it is 1180
octets, which every IPv6 path carries, and there is nothing to state.

A record above that size is offered to lwIP whole, and what happens to that
first attempt is `IP_FRAG`'s decision rather than the adapter's, or
`LWIP_IPV6_FRAG`'s over IPv6, which lwIP also defaults on. Only the
outcome where lwIP reports that the send failed is recoverable: the sender then
recognises a record that could not have fitted, trims it on a UTF-8 codepoint
boundary and sends again. That is so whatever made the send fail: a record
above that size refused for want of a route or of memory is trimmed too, and
is sent short where the second attempt succeeds and kept whole for the
next `SolidSyslog_Service` call where it does not.

- **`IP_FRAG=1`**, lwIP's default: lwIP attempts to fragment the datagram and
  submits the fragments to your interface. Submission is reported as success, so
  the record is not trimmed - this is the case RFC 5426 section 3.2 warns about, where
  a lost fragment costs the whole record and some collectors and middleboxes
  drop fragments outright.
- **`IP_FRAG=0`**: lwIP compiles the length check out of its send path
  altogether and hands the over-length packet to your driver. A driver that
  drops it and answers `ERR_OK` loses the record while the store counts it
  delivered; a driver that answers an error fails the send, and the record is
  then trimmed and delivered short.

Setting `IP_FRAG=0` is therefore the configuration that lets an over-large
record be recovered, and it depends on your driver reporting the rejection
rather than swallowing it.

No record reaches that size at the default `SOLIDSYSLOG_MAX_MESSAGE_SIZE`. These
fates apply where the tunable has been raised past what the datagram reports -
noting that the tunable is library-wide rather than per-transport, so a value
chosen for this path applies to every transport the instance uses.

### Dead-peer detection is yours to size

The stream sets the keepalive timings on its own connection, so the
`SOLIDSYSLOG_TCP_KEEPALIVE_*` tunables govern it and no other connection in your
system is affected.

How much of that the stack honours depends on one `lwipopts.h` setting.
`LWIP_TCP_KEEPALIVE=1` makes the probe interval and count per-connection fields,
and every keepalive tunable applies. Without it those two are compile-time constants the
stack applies to every connection, so the idle period is still yours and the
other two come from `TCP_KEEPINTVL_DEFAULT` and `TCP_KEEPCNT_DEFAULT`. Either way
a silent peer is first probed when the idle tunable elapses.

This governs the idle case only. A connection actually carrying records notices
a dead peer sooner: lwIP's send buffer fills, the write fails, and the stream
closes itself so the sender reconnects.

### Resolution is trusted as the stack returns it

The DNS resolver forwards what lwIP answers. A deployment that cannot trust its
DNS should give the collector a numeric address, so that no resolution step
exists to be poisoned.

### The collector may be on an IPv4 or an IPv6 network

On a stack built for both families both resolvers answer in either, and the
datagram and the TCP stream send to whichever they answered in. Nothing is wired differently for it, and on a stack built for IPv4 alone
nothing changes.

- **A name is asked for only in a family the device has an address in**, an
  IPv6 link-local address or a loopback address not counting. With an address
  in both, or in neither, lwIP asks in the order `LWIP_DNS_ADDRTYPE_DEFAULT`
  states, which on a stack built for both is IPv4 first unless your
  `lwipopts.h` says otherwise. An address given as the host is taken as
  written.
- **Over TCP and TLS a collector that does not answer at one address is tried
  at its address in the other family.** lwIP's lookup answers with one
  address, so where the order was lwIP's own the send after a failed
  connection asks for the name's address in the other family alone, and the
  sender stays with the address that answered. A name with no address in the
  other family is looked up once more as it was the first time, and so is
  tried at the same address again. Over UDP the first address alone is used.
- **A link-local collector is named with its zone**, the lwIP interface it is
  reached through, as in `fe80::1%en0`. lwIP reads the zone from release 2.2.0,
  and the scope then travels with the address; an earlier release takes the
  address without it. A zone that names no interface the stack has does not
  resolve.
- **The interface's IPv6 address is yours to give.** The pack configures no
  address in either family.

### Pool sizing is yours, and exhaustion is silent at the stack

`PBUF_POOL_SIZE`, `MEMP_NUM_TCP_PCB` and `MEMP_NUM_UDP_PCB` must cover the
instances you create alongside everything else using the stack. lwIP itself
reports nothing when a pool runs out. A `MEMP_NUM_TCP_PCB` shortage is the one
the adapter names: `tcp_new` answers no pcb, and the stream reports
`ENDPOINT_UNAVAILABLE` at `ERROR` once, on the first attempt that finds the pool
short, and again only once a connection has succeeded or a different connect
failure has been reported in between. A shortage of UDP
pcbs or pbufs fails the datagram's open or a send with no event of the adapter's
own, and reaches you as the sender's delivery failure.
