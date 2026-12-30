# lwIP (Sockets API) setup

Wiring the adapters so a sender can resolve its destination and send to it.
[lwIP (Sockets API)](index.md) covers what the pack fills and what your build
must enable; the config fields are documented on the structs themselves. This
page is the wiring.

## What to link

```cmake
set(SOLIDSYSLOG_PLATFORMS "LwipSocket;<OsPrimitives>")
target_link_libraries(my_app PRIVATE SolidSyslog SolidSyslog::LwipSocket)
```

The placeholders are whichever platforms the [capability matrix](../index.md)
says fill the rest of what your build needs. See
[naming your platforms](../../build-integration.md#cmake) for how the list is
read.

## What your lwipopts.h must say

```c
#define NO_SYS          0
#define LWIP_SOCKET     1
#define LWIP_NETCONN    1
#define LWIP_DNS        1
#define LWIP_UDP        1   /* the datagram */
#define LWIP_TCP        1   /* the stream */
#define LWIP_SOCKET_SELECT 1 /* the stream's bounded connect; on by default */
#define ARP_QUEUEING    1   /* keeps a burst sent while ARP resolves */
```

`errno` has to reach the adapters as well, because they read it after a refused
call. [What your build must enable](index.md#what-your-build-must-enable) has
the ways lwIP lets you say where it comes from.

Turning the sockets layer on grows the upstream build as well as the
configuration: lwIP compiles `api/sockets.c`, `api/api_lib.c`, `api/api_msg.c`,
`api/netbuf.c` and `api/netdb.c`, which cost on the order of 12 KB of flash on a
Cortex-M3. Budget for it before choosing this tier.

That figure is measured, not estimated: the five files compiled from lwIP 2.2.1
with GCC 12.2 at `-Os` against the options in `Bdd/Targets/CmsisLwip/lwipopts.h`
total 12.1 KB of code, and 14.3 KB at `-O2`. Your own options move it - every `LWIP_*` feature
the sockets layer wraps adds or removes code - so read it as the scale rather
than the number.

## Drawing the pieces

```c
#include "SolidSyslogLwipSocketAddress.h"
#include "SolidSyslogLwipSocketDatagram.h"
#include "SolidSyslogLwipSocketResolver.h"
#include "SolidSyslogLwipSocketTcpStream.h"

struct SolidSyslogAddress*  address  = SolidSyslogLwipSocketAddress_Create();
struct SolidSyslogResolver* resolver = SolidSyslogLwipSocketResolver_Create();

/* For syslog over UDP. NULL leaves the IPv4 payload limit at the
   SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT tunable; supply a getter where the limit
   has to move at runtime. */
struct SolidSyslogDatagram* datagram = SolidSyslogLwipSocketDatagram_Create(NULL);

/* For syslog over TCP, and as the byte transport under a TLS stream. NULL
   leaves the connect deadline at the SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS
   tunable; supply a getter where the deadline has to move at runtime. */
struct SolidSyslogStream* stream = SolidSyslogLwipSocketTcpStream_Create(NULL);
```

The stream and the datagram each take a configuration, and each only for the
one thing you alone can decide: the stream's connect deadline, and the IPv4
payload the path carries, which the stack cannot discover. Nothing else in the
pack has anything only you can decide. One address, one resolver and one
transport serve one sender. The pool sizes that
bound how many you may draw are in
[Adding it to your build](../../build-integration.md#tunables); drawing past them
reports `CRITICAL`. A datagram, stream or resolver drawn past its pool is the
Null object, so a sender wired with one delivers nothing. An address drawn past
its pool is a shared fallback instead; raise `SOLIDSYSLOG_ADDRESS_POOL_SIZE` so
that no sender draws it.

## A collector on an IPv6 network

The pieces above reach an IPv4 collector. Where the collector may have an IPv6
address, build the stack with `LWIP_IPV6=1`, and create the resolver with
`SolidSyslogLwipSocketDualStackResolver_Create` and, for UDP, the datagram with
`SolidSyslogLwipSocketDualStackDatagram_Create`. The address and the TCP stream
are the ones above. Nothing else changes: the host your endpoint callback gives
is a name, an IPv4 address or an IPv6 one.

```c
#include "SolidSyslogLwipSocketDualStackDatagram.h"
#include "SolidSyslogLwipSocketDualStackResolver.h"

struct SolidSyslogResolver* resolver = SolidSyslogLwipSocketDualStackResolver_Create();

/* NULL leaves each family's payload limit at its default; the config states
   one per family where you know what the path carries. */
struct SolidSyslogDatagram* datagram = SolidSyslogLwipSocketDualStackDatagram_Create(NULL);
```

Wire the two together. The IPv4 datagram's socket is an IPv4 one, so beside the
dual-stack resolver it fails every send to an IPv6 collector.
[Which family is used](index.md#a-collector-on-an-ipv6-network-is-reached-by-the-dual-stack-classes)
has what the pair does with a collector that has both.

The interface needs an IPv6 address before the first record is sent, which is
your network bring-up's to give it; the pack configures no address in either
family.

## Resolving by name

The resolver takes the destination host as given and asks lwIP for an IPv4
address, applying your port to the answer. A numeric literal resolves without
touching the network; a name needs a DNS server your stack can reach.

Where there is no DNS server, `DNS_LOCAL_HOSTLIST` maps names statically and
resolves entirely on-device:

```c
#define LWIP_DNS                1
#define DNS_LOCAL_HOSTLIST      1
#define DNS_LOCAL_HOSTLIST_INIT \
    { DNS_LOCAL_HOSTLIST_ELEM("collector", IPADDR4_INIT_BYTES(10, 0, 2, 2)) }
```

## The one thing that will catch you out

Neither transport waits on a peer, so this is about the resolve alone: it blocks
the calling task, and that task must not be the tcpip thread. The call
hands the lookup to that thread and waits for it, so asking from inside a
callback lwIP invoked waits for a thread that is waiting for you.

Call `SolidSyslog_Service` from an ordinary task, and the resolve that happens
inside it is safe.

## Which build this pack suits

One where lwIP is built with `NO_SYS=0` and a task can afford to block while the
stack answers. That is what buys the absence of a marshal seam and of any
per-call hop. Where your build cannot host the sockets layer, the
[capability matrix](../index.md) is the place to choose from.

## When it does not work

Install an error handler before you start; [error severity](../../error-severity.md)
says what each level is telling you.
