# Posix setup

Wiring the POSIX adapters. [Posix](index.md) covers what they fill and what
they leave to you; the config fields are documented on the structs themselves.

## What to link

POSIX is a stable system interface rather than a header-configured upstream, so
the adapters compile straight into `libSolidSyslog.a`. There is nothing extra to
link:

```cmake
set(SOLIDSYSLOG_PLATFORMS "Posix")
```

## Wiring a sender

```c
struct SolidSyslogResolver* resolver = SolidSyslogPosixResolver_Create();
struct SolidSyslogAddress*  address  = SolidSyslogPosixAddress_Create();
struct SolidSyslogStream*   stream   = SolidSyslogPosixTcpStream_Create(NULL);

static struct SolidSyslogStreamSenderConfig senderConfig;
senderConfig = (struct SolidSyslogStreamSenderConfig) {0};
senderConfig.Resolver = resolver;
senderConfig.Stream   = stream;
senderConfig.Address  = address;
senderConfig.Endpoint = MyEndpoint;
struct SolidSyslogSender* sender = SolidSyslogStreamSender_Create(&senderConfig);
```

For UDP, build a `SolidSyslogPosixDatagram` and a `SolidSyslogUdpSender`
instead; the resolver and address are the same. Passing `NULL` to the TCP
stream takes the default connect budget - supply a config to override it per
instance.

Tear down in reverse order, and destroy everything you created.

## A collector on an IPv6 network

The wiring above reaches an IPv4 collector. Where the collector may have an
IPv6 address, create the resolver with `SolidSyslogPosixDualStackResolver_Create`
and, for UDP, the datagram with `SolidSyslogPosixDualStackDatagram_Create`. The
address and the TCP stream are the ones above. Nothing else changes: the host
your endpoint callback gives is a name, an IPv4 address or an IPv6 one.

```c
struct SolidSyslogResolver* resolver = SolidSyslogPosixDualStackResolver_Create();
struct SolidSyslogDatagram* datagram = SolidSyslogPosixDualStackDatagram_Create();
```

Wire the two together. The IPv4 datagram sends only to an IPv4 address, so
beside the dual-stack resolver it fails every send to an IPv6 collector.
[Which family is used](index.md#a-collector-on-an-ipv6-network-is-reached-by-the-dual-stack-classes)
has what the pair does with a collector that has both.

## The callbacks

`SolidSyslogConfig` takes the clock, hostname and process id as callbacks
rather than components, and this platform supplies one of each ready to use:
`SolidSyslogPosix_GetTimestamp`, `SolidSyslogPosix_GetHostname` and
`SolidSyslogPosix_GetProcessId`. Use them directly, or wrap your own if the values
should come from somewhere other than the operating system.

## Threading

If your application logs from one thread and drains from another, put a
circular buffer between them with `SolidSyslogPosixMutex` filling the mutex
role. Where `Log` and `Service` run on the same thread, inject
`SolidSyslogNullMutex_Get()` instead: a NULL mutex is refused as bad configuration and
Create returns the Null buffer.

## Logging from a second process

[A second process logs through a channel](index.md#a-second-process-logs-through-a-channel)
has what the channel guarantees and what it leaves to you. In the process that
holds the logger, create a receiver beside it and service it:

```c
#include "SolidSyslogPosixChannelReceiver.h"

static struct SolidSyslogPosixChannelReceiverConfig receiverConfig;
receiverConfig = (struct SolidSyslogPosixChannelReceiverConfig) {0};
receiverConfig.Logger     = logger;
receiverConfig.SocketPath = "/run/myapp/syslog.sock";
receiverConfig.Mode       = 0660;
struct SolidSyslogPosixChannelReceiver* receiver =
    SolidSyslogPosixChannelReceiver_Create(&receiverConfig);

/* Wherever the application calls SolidSyslog_Service: */
while (SolidSyslogPosixChannelReceiver_Service(receiver))
{
}
```

In each process that logs, create a channel on the same path and log through
it in place of the logger:

```c
#include "SolidSyslogChannel.h"
#include "SolidSyslogPosixChannel.h"

static struct SolidSyslogPosixChannelConfig channelConfig;
channelConfig = (struct SolidSyslogPosixChannelConfig) {0};
channelConfig.SocketPath   = "/run/myapp/syslog.sock";
channelConfig.GetAppName   = MyAppName;
channelConfig.GetProcessId = MyProcessId;
struct SolidSyslogChannel* channel = SolidSyslogPosixChannel_Create(&channelConfig);

SolidSyslogChannel_Log(channel, &message);
```

That process links the library and creates no logger. Destroy the receiver
before the logger it serves.

## When it does not work

Install an error handler before you start; [error severity](../../error-severity.md)
says what each level is telling you.
