# Windows setup

Wiring the Win32 and Winsock adapters. [Windows](index.md) covers what they
fill and what they leave to you; the config fields are documented on the
structs themselves.

## What to link

Win32 and Winsock are stable system interfaces, so the adapters compile
straight into the static library. `ws2_32`, which the Winsock adapters need, is
on the library's public link interface, so a CMake consumer has nothing extra to
link; a consumer building the sources itself adds `ws2_32.lib`:

```cmake
set(SOLIDSYSLOG_PLATFORMS "Windows")
```

## Initialise Winsock first

Winsock must be started before any sender is created, and stopped once every
socket is closed. The adapter does not do this for you: Winsock belongs to the
process, not to this library, and a process that already uses sockets has
started it for its own reasons. Startup and cleanup are reference-counted, so
match each successful `WSAStartup` with one `WSACleanup` and let the last one
out do the teardown:

```c
WSADATA wsaData;
(void) WSAStartup(MAKEWORD(2, 2), &wsaData);
/* ... create, use and destroy your senders ... */
(void) WSACleanup();
```

## Wiring a sender

```c
struct SolidSyslogResolver* resolver = SolidSyslogWinsockResolver_Create();
struct SolidSyslogAddress*  address  = SolidSyslogWinsockAddress_Create();
struct SolidSyslogStream*   stream   = SolidSyslogWinsockTcpStream_Create(NULL);

static struct SolidSyslogStreamSenderConfig senderConfig;
senderConfig = (struct SolidSyslogStreamSenderConfig) {0};
senderConfig.Resolver = resolver;
senderConfig.Stream   = stream;
senderConfig.Address  = address;
senderConfig.Endpoint = MyEndpoint;
struct SolidSyslogSender* sender = SolidSyslogStreamSender_Create(&senderConfig);
```

For UDP, build a `SolidSyslogWinsockDatagram` and a `SolidSyslogUdpSender`
instead. Tear down in reverse order, before `WSACleanup`.

## A collector on an IPv6 network

The wiring above reaches an IPv4 collector. Where the collector may have an
IPv6 address, create the resolver with
`SolidSyslogWinsockDualStackResolver_Create` and, for UDP, the datagram with
`SolidSyslogWinsockDualStackDatagram_Create`. The address and the TCP stream
are the ones above. Nothing else changes: the host your endpoint callback
gives is a name, an IPv4 address or an IPv6 one.

```c
struct SolidSyslogResolver* resolver = SolidSyslogWinsockDualStackResolver_Create();
struct SolidSyslogDatagram* datagram = SolidSyslogWinsockDualStackDatagram_Create();
```

Wire the two together. The IPv4 datagram sends only to an IPv4 address, so
beside the dual-stack resolver it fails every send to an IPv6 collector.
[Which family is used](index.md#a-collector-on-an-ipv6-network-is-reached-by-the-dual-stack-classes)
has what the pair does with a collector that has both.

## The callbacks

`SolidSyslogConfig` takes the clock, hostname and process id as callbacks, and
this platform supplies one of each: `SolidSyslogWindows_GetTimestamp`,
`SolidSyslogWindows_GetHostname` and `SolidSyslogWindows_GetProcessId`.

## Threading

If your application logs from one thread and drains from another, put a
circular buffer between them with `SolidSyslogWindowsMutex` filling the mutex
role. This platform also fills the atomic counter role, so the sequence number
behind gap detection needs no separate component.

## When it does not work

Install an error handler before you start; [error severity](../../error-severity.md)
says what each level is telling you.
