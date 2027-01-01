# Zephyr setup

Wiring the pack into a Zephyr application so that a logger can send over UDP
or TCP and keep its store in files or directly on a flash partition, sealed or
encrypted.
[Zephyr](index.md) covers what the pack fills and what your build must enable;
the config fields are documented on the structs themselves. This page is the
wiring.

[`solid-syslog-example-zephyr`](https://github.com/cososo-ltd/solid-syslog-example-zephyr/tree/release/0.7.0)
is a worked example: a Zephyr application that names the module in its
`west.yml` and takes its logger from `prj.conf`, with one commit for each
stage of adding it.

## What to name

A Zephyr application links no library target of ours. It names the repository
as a Zephyr module and turns the library on in Kconfig;
[Adding it to your build](../../build-integration.md#zephyr) has both steps.
The module then builds the pack's classes beside Core, and puts their headers
on the include path with Core's.

## What your prj.conf must say

```text
CONFIG_SOLIDSYSLOG=y

CONFIG_NETWORKING=y
CONFIG_NET_IPV4=y
CONFIG_NET_UDP=y
CONFIG_NET_TCP=y
CONFIG_NET_SOCKETS=y
```

[What your build must enable](index.md#what-your-build-must-enable) has the
symbol for each class and what it needs. `CONFIG_NET_IPV6=y`, beside
`CONFIG_NET_IPV4` or in its place, reaches a collector on an IPv6 network with
the same wiring; [IPv4 and IPv6](index.md#ipv4-and-ipv6) says which address
is used.

## A logger from prj.conf

The pack can create the logger and everything under it before `main()` runs,
so that an application wires nothing. One rule divides what the application
says: what is settled when the firmware is built is in Kconfig, and what is
known only once the device runs the logger asks for, by calling functions the
application defines under the names `SolidSyslogZephyrLoggerApplication.h`
gives. The application holds each answer, and makes no call to say that one
has changed. Code that only logs includes `SolidSyslogZephyrLogger.h` and sees
none of them.

```text
CONFIG_SOLIDSYSLOG_LOGGER=y
CONFIG_SOLIDSYSLOG_LOGGER_TCP=y
CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TCP=y
CONFIG_SOLIDSYSLOG_LOGGER_APP_NAME="pump-controller"
```

```c
#include "SolidSyslog.h"
#include "SolidSyslogZephyrLogger.h"
#include "SolidSyslogZephyrLoggerApplication.h"

SolidSyslog_Log(SolidSyslogZephyrLogger_Get(), &message);

/* The collector the device was given where it was installed. */
void SolidSyslogZephyrLogger_GetCollector(struct SolidSyslogZephyrLoggerCollector* collector)
{
    k_mutex_lock(&settingsLock, K_FOREVER);
    memcpy(collector->Host, settings.CollectorHost, sizeof(collector->Host));
    collector->Port = settings.CollectorPort;
    k_mutex_unlock(&settingsLock);
}

/* Moved once a change to those settings is in place. */
uint32_t SolidSyslogZephyrLogger_GetCollectorVersion(void)
{
    return (uint32_t) atomic_get(&settingsVersion);
}
```

The collector is not in Kconfig, because the person who sets it is the one
who installs the device, not the one who builds its firmware. Every build of
the logger defines those two functions, and one that does not fails at link.
The logger takes records from the first call and holds them while the host it
is given is empty. The struct's doc comment has what each field means and what
one left alone falls back to, and the functions' say when each is called.

The logger has a buffer, a UDP sender, a TCP sender where you ask for one, the
meta structured-data element and a thread that calls `SolidSyslog_Service`.
Each symbol under `SOLIDSYSLOG_LOGGER` says in its help what it chooses.

- A build with no transport on is refused when it is configured.
- With `CONFIG_SOLIDSYSLOG_LOGGER_ASKS_CAPTURE_STATE` the application
  defines `SolidSyslogZephyrLogger_GetCaptureState`, for a device that may be
  told not to capture. Without it the logger always captures.
- With `CONFIG_SOLIDSYSLOG_LOGGER_TIME_QUALITY` the application defines
  `SolidSyslogZephyrLogger_GetTimeQuality`, and a build without it does not
  link.
- With `CONFIG_SOLIDSYSLOG_LOGGER_ORIGIN` each record carries the origin
  element. Its `swVersion` is the application's version, from the `VERSION`
  file beside the application's `CMakeLists.txt`, and there is no symbol to
  set for it. An application with no `VERSION` file sends no `swVersion`.
- With `CONFIG_SOLIDSYSLOG_LOGGER_STRUCTURED_DATA_COUNT` above 0 the
  application adds that many elements of its own to every record, after the
  logger's. It defines `SolidSyslogZephyrLogger_GetStructuredData`, which the
  logger calls with each index as it is created, so each object exists before
  `main`. [Structured data](../../structured-data.md) says how to write one.
  Structured data for one record needs nothing from Kconfig: it goes to
  `SolidSyslog_LogWithSd` or `SolidSyslogChannel_LogWithSd` with the handle
  the logger gives.
- `SolidSyslogZephyrLogger_GetChannel` exists only with
  `CONFIG_SOLIDSYSLOG_LOGGER_CHANNEL`. The channel's handle is in
  `SolidSyslogZephyrChannelPartition`, which the application adds to the
  memory domain of each thread that logs from user mode, as
  [Logging from user mode](#logging-from-user-mode) describes.
- The logger is created at the `APPLICATION` initialisation level. A call to
  `SolidSyslogZephyrLogger_Get` before that returns `NULL`.
- The logger installs the error handler Kconfig chooses before it creates
  anything, so a fault met while it is created is reported too. In a build
  with Zephyr's logging, `CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_LOG` is the
  default, and each fault is a line in Zephyr's log from the module
  `solidsyslog`, at the level its severity maps to. With
  `CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_APPLICATION` the application
  defines `SolidSyslogZephyrLogger_HandleError`, and a build without it does
  not link. `CONFIG_SOLIDSYSLOG_LOGGER_ERROR_HANDLER_NONE` installs none, and
  is the default in a build without Zephyr's logging: every fault is then
  silent until the application installs a handler, and one installed in
  `main` misses what was reported while the logger was created.
- The pool sizes default to what the logger itself draws. An application that
  creates more of a class beside it raises that class's pool size.

### The logger's store

The same logger keeps a store when Kconfig gives it one, in files or directly
on a flash partition:

```text
CONFIG_SOLIDSYSLOG_LOGGER_STORE_FILES=y
CONFIG_SOLIDSYSLOG_LOGGER_STORE_PATH_PREFIX="/lfs/syslog"
```

```text
CONFIG_SOLIDSYSLOG_LOGGER_STORE_FLASH=y
```

```dts
/ {
    chosen {
        solidsyslog,store-partition = &store_partition;
    };
};
```

A flash partition is opened when the logger is created, so its device has to
be ready by then. Nothing is read from or written to the partition or the
volume until the logger's first service pass. A volume the application mounts
later than that needs `CONFIG_SOLIDSYSLOG_LOGGER_ASKS_STORE_READY`:
the logger then asks `SolidSyslogZephyrLogger_IsStoreReady`, which the
application defines, at each service pass, and while the answer is false
records wait in the buffer and the store reads and writes nothing.

A policy seals each stored record under a PSA key the device holds:

```text
CONFIG_SOLIDSYSLOG_LOGGER_STORE_POLICY_AES_GCM=y
CONFIG_SOLIDSYSLOG_LOGGER_STORE_KEY_ID=0x30000000
```

```c
/* True once the key is under that id. */
bool SolidSyslogZephyrLogger_IsStoreReady(void)
{
    return atomic_get(&storeKeyIsHeld) != 0;
}
```

- Kconfig holds the key's id and never the key. A chosen id names a
  persistent key, which PSA keeps in Zephyr's secure storage or in TF-M; how
  well that storage protects the key is your platform's to establish.
- A keyed policy always has the logger ask, because a record that cannot be
  sealed is lost. The function above is therefore not optional: answer true
  once the key has been provisioned or found.
- A build with a keyed policy and no key id is refused when it is configured.
- [A stored record is sealed under a key PSA holds](index.md#a-stored-record-is-sealed-under-a-key-psa-holds)
  has what each key must permit.

### The logger over TLS

The same logger sends over TLS when Kconfig names the security tag its trust
anchors are registered under:

```text
CONFIG_NET_SOCKETS_SOCKOPT_TLS=y
CONFIG_SOLIDSYSLOG_LOGGER_TLS=y
CONFIG_SOLIDSYSLOG_LOGGER_DEFAULT_TLS=y
CONFIG_SOLIDSYSLOG_LOGGER_TLS_TRUST_TAG=1
```

```c
tls_credential_add(1, TLS_CREDENTIAL_CA_CERTIFICATE, anchors, sizeof(anchors));
```

- The credentials are read at each connection, so they may be registered
  after the logger is created. Answer with the collector's host once they
  are in place.
- `CONFIG_SOLIDSYSLOG_LOGGER_TLS_CLIENT_TAG` names the tag of the
  device's own certificate and private key, and makes the connection mutual
  TLS.
- The name the collector's certificate must be for is the collector's host,
  unless the collector's `TlsPeerName` or
  `CONFIG_SOLIDSYSLOG_LOGGER_TLS_PEER_NAME` gives another. Give one
  where the host is an address.
- The name is checked unless
  `CONFIG_SOLIDSYSLOG_LOGGER_TLS_VERIFY_PEER_NAME` is turned off; its
  help says what that accepts.
- A TLS build that names no trust tag is refused when it is configured.
- Pinned fingerprints, and telling the logger that a credential under a tag
  has been replaced, are for an application that wires its own stream, as
  [Sending over TLS](#sending-over-tls) describes. That section also has what
  Zephyr's own configuration must say.

The rest of this page is for an application that wires its own pipeline.

## Drawing the pieces

```c
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrAtomicCounter.h"
#include "SolidSyslogZephyrDatagram.h"
#include "SolidSyslogZephyrMutex.h"
#include "SolidSyslogZephyrResolver.h"
#include "SolidSyslogZephyrStream.h"
#include "SolidSyslogZephyrSysUpTime.h"

struct SolidSyslogMutex*         mutex    = SolidSyslogZephyrMutex_Create();
struct SolidSyslogAtomicCounter* counter  = SolidSyslogZephyrAtomicCounter_Create();
struct SolidSyslogAddress*       address  = SolidSyslogZephyrAddress_Create();
struct SolidSyslogResolver*      resolver = SolidSyslogZephyrResolver_Create();

/* NULL leaves the IPv4 payload limit to the stack, and to the
   SOLIDSYSLOG_UDP_IPV4_PAYLOAD_LIMIT tunable where the stack reports none;
   supply a getter to state one yourself. */
struct SolidSyslogDatagram* datagram = SolidSyslogZephyrDatagram_Create(NULL);

/* NULL leaves the stream's deadline, for a connect and for a send that waits
   for room, at the SOLIDSYSLOG_TCP_CONNECT_TIMEOUT_MS tunable; supply a
   getter to set it at run time. */
struct SolidSyslogStream* stream = SolidSyslogZephyrStream_Create(NULL);
```

Each goes where its role is asked for:

- The mutex goes under a buffer shared between the threads that log and the
  thread that calls `SolidSyslog_Service`.
- The counter and `SolidSyslogZephyr_GetSysUpTime` go into the meta
  structured-data element's config, for its sequenceId and sysUpTime.
- The resolver, the datagram and an address go into a UDP sender's config.
- The resolver, the stream and an address go into a stream sender's config.

A datagram, a stream and an address each serve one sender. The resolver holds
nothing between lookups, so one serves every sender.

The pool sizes that bound how many you may draw are Kconfig symbols, listed in
[Adding it to your build](../../build-integration.md#tunables-from-kconfig);
drawing past one reports `CRITICAL`.

## A service thread that waits

`SolidSyslog_Service` says through its return value what the thread calling it
should do next, so that thread need not poll. Wrap the buffer in a
`SolidSyslogZephyrSignalBuffer`, which gives a semaphore after each record is
written, and wait on that semaphore when Service has nothing left to do:

```c
#include "SolidSyslogZephyrSignalBuffer.h"

K_SEM_DEFINE(logged, 0, 1);

struct SolidSyslogBuffer* buffer = SolidSyslogZephyrSignalBuffer_Create(ring, &logged);

void ServiceThread(void* logger, void* unused1, void* unused2)
{
    ARG_UNUSED(unused1);
    ARG_UNUSED(unused2);
    for (;;)
    {
        switch (SolidSyslog_Service(logger))
        {
            case SOLIDSYSLOG_SERVICE_READY:
                break;
            case SOLIDSYSLOG_SERVICE_IDLE:
                (void) k_sem_take(&logged, K_FOREVER);
                break;
            default:
                (void) k_sem_take(&logged, K_SECONDS(1));
                break;
        }
    }
}
```

`ring` is the buffer the records wait in, and `buffer` is what the logger's
config names. A record logged through a channel gives the semaphore as any
other does.

`READY` means there is more to do at once. `IDLE` means nothing is left, and
the next log gives the semaphore. Anything else is a record waiting on the
sender, or a logger that has halted, so the thread tries again after a pause,
or sooner if something is logged. The semaphore counts to one, so a log that
lands between Service returning and the wait is not missed.

## Resolving the collector

The resolver takes the destination host as you give it and applies your port
to the answer. A numeric host resolves on the device, with nothing more built
in. A name goes to Zephyr's DNS resolver, which needs `CONFIG_DNS_RESOLVER`
and a server your device can reach: one named in `CONFIG_DNS_SERVER1`, or one
your DHCP lease supplies. On `native_sim` the host resolves it, as
[Running on native_sim](#running-on-native_sim) describes.

## The time and the hostname

`SolidSyslogZephyr_GetTimestamp` is the config's `Clock`. Set Zephyr's
realtime clock with `sys_clock_settime` once you know the time; until then
records carry no timestamp. `SolidSyslogZephyr_GetHostname` is the config's
`GetHostname`, and reports
[Zephyr's hostname](index.md#the-hostname-is-the-one-your-build-names).

## The store's files

Mount your filesystem, then give the block device a file and a path prefix
that starts with the mount point:

```c
#include "SolidSyslogFileBlockDevice.h"
#include "SolidSyslogZephyrFsFile.h"

struct SolidSyslogFile*        file   = SolidSyslogZephyrFsFile_Create();
struct SolidSyslogBlockDevice* device = SolidSyslogFileBlockDevice_Create(file, "/lfs/STORE", blockSize);
```

`CONFIG_FILE_SYSTEM=y` builds the file, beside whichever filesystem you
mount. [A file is a path under your mount](index.md#a-file-is-a-path-under-your-mount)
says what the file needs of it.

## A store on a flash partition

For a store with no filesystem under it, give Core's flash block device a NOR
flash over a partition of your devicetree, in place of the file block device:

```c
#include <zephyr/storage/flash_map.h>

#include "SolidSyslogNorFlash.h"
#include "SolidSyslogNorFlashBlockDevice.h"
#include "SolidSyslogZephyrNorFlash.h"

const struct SolidSyslogZephyrNorFlashConfig flashConfig = {PARTITION_ID(store_partition)};
struct SolidSyslogNorFlash* flash = SolidSyslogZephyrNorFlash_Create(&flashConfig);

const struct SolidSyslogNorFlashBlockDeviceConfig deviceConfig = {
    .Flash = flash,
    .FirstBlock = 0U,
    .BlockCount = SolidSyslogNorFlash_GetBlockCount(flash),
    .BlockSize = 0U,
};
struct SolidSyslogBlockDevice* device = SolidSyslogNorFlashBlockDevice_Create(&deviceConfig);
```

`store_partition` is the partition's node label, which `PARTITION_ID` turns
into its id. `CONFIG_FLASH=y`, `CONFIG_FLASH_MAP=y` and
`CONFIG_FLASH_PAGE_LAYOUT=y` build the flash.
[A NOR flash is a partition of the flash map](index.md#a-nor-flash-is-a-partition-of-the-flash-map)
says what it needs of the partition and its driver.

## Sealing the store

Turn PSA Crypto on with the algorithm and key type each policy needs, import
or provision the key, and give the policy its id:

```text
CONFIG_PSA_CRYPTO=y
CONFIG_PSA_WANT_ALG_GCM=y
CONFIG_PSA_WANT_KEY_TYPE_AES=y
```

```c
#include <psa/crypto.h>

#include "SolidSyslogZephyrAesGcmPolicy.h"

psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
psa_set_key_type(&attributes, PSA_KEY_TYPE_AES);
psa_set_key_bits(&attributes, 256);
psa_set_key_algorithm(&attributes, PSA_ALG_GCM);
psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);

psa_key_id_t key = PSA_KEY_ID_NULL;
psa_status_t status = psa_import_key(&attributes, keyBytes, 32, &key);

struct SolidSyslogSecurityPolicy* policy = NULL;
if (status == PSA_SUCCESS)
{
    const struct SolidSyslogZephyrAesGcmPolicyConfig config = {key};
    policy = SolidSyslogZephyrAesGcmPolicy_Create(&config);
}
```

Do not create the store when the import fails.
[When it does not work](index.md#when-it-does-not-work) has what a policy
created without a key is, and what else makes one.

The policy goes into the block store's config. `SolidSyslogZephyrHmacSha256Policy`
is wired the same way, under an HMAC key.
[A stored record is sealed under a key PSA holds](index.md#a-stored-record-is-sealed-under-a-key-psa-holds)
has what each key must permit and who starts PSA.

## Sending over TLS

Register the credentials with Zephyr, then give the stream the tags. The
stream's header brings in Zephyr's credentials API:

```c
#include "SolidSyslogZephyrStream.h"

enum
{
    COLLECTOR_CA_TAG = 1
};

static const sec_tag_t tags[] = {COLLECTOR_CA_TAG};
static const struct SolidSyslogZephyrStreamTls tls = {
    .SecurityTags = tags,
    .SecurityTagCount = 1,
    .PeerHostname = "collector.example.com",
    .VerifyPeerName = true,
};

int rc = tls_credential_add(COLLECTOR_CA_TAG, TLS_CREDENTIAL_CA_CERTIFICATE, caCertificate, caCertificateSize);
struct SolidSyslogStream* stream = NULL;
if (rc == 0)
{
    struct SolidSyslogZephyrStreamConfig config = {.Tls = &tls};
    stream = SolidSyslogZephyrStream_Create(&config);
}
```

Do not create the stream when the credential is not registered. For mutual
TLS, register the client certificate and its key under a second tag and name
both.

A collector that presents a self-signed certificate needs no certificate
authority: register that certificate as the trust anchor.

To authorise the collector by the fingerprint of its certificate, create the
stream with `SolidSyslogZephyrStream_CreatePinned` and give it the
fingerprints. With a trust anchor registered the collector must satisfy both.
With none, the fingerprint alone authorises it, and the stream needs no tags
and no credential registered:

```c
static const char* const fingerprints[] = {
    "sha-256:5E:9A:..." /* the collector certificate's SHA-256, as 32 hex pairs */
};
static const struct SolidSyslogZephyrStreamTls tls = {
    .PeerHostname = "collector.example.com",
    .VerifyPeerName = true,
};
static const struct SolidSyslogZephyrStreamConfig config = {.Tls = &tls};

struct SolidSyslogStream* stream = SolidSyslogZephyrStream_CreatePinned(&config, fingerprints, 1);
```

`SolidSyslogZephyrStream_CreatePinned` is built only with
`CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_PEER_INSPECTION`. A build without it
that calls the function fails at link with an undefined reference to it.

That symbol needs `CONFIG_MBEDTLS_HAVE_TIME_DATE`, so that a fingerprint does
not authorise a certificate outside its validity period. A device with no
clock to check against sets
`CONFIG_SOLIDSYSLOG_ZEPHYR_STREAM_TLS_NO_VALIDITY_CHECK` in its place, and
then accepts an expired certificate that matches.

A fingerprint changes when the collector's certificate is renewed, so list the
next certificate's beside the current one before the renewal.

```text
CONFIG_NET_SOCKETS_SOCKOPT_TLS=y
CONFIG_NET_SOCKETS_TLS_CERT_VERIFY_CALLBACK=y
CONFIG_MBEDTLS_ENABLE_HEAP=y
CONFIG_MBEDTLS_HEAP_SIZE=60000
CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN=7168
```

Enable the ciphersuites your collector offers as well.
[TLS is a socket type](index.md#tls-is-a-socket-type) has what the stream
leaves to Zephyr and to your build.

## Logging from user mode

[A thread in user mode logs through a channel](index.md#a-thread-in-user-mode-logs-through-a-channel)
has what the channel guarantees and what it leaves to you. Create the channel
in supervisor mode, put its partition in the thread's memory domain, and hand
the thread the channel in memory it can read:

```c
#include <zephyr/app_memory/app_memdomain.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/libc-hooks.h>

#include "SolidSyslogChannel.h"
#include "SolidSyslogZephyrChannel.h"

K_APPMEM_PARTITION_DEFINE(app_partition);
K_APP_BMEM(app_partition) static struct SolidSyslogChannel* channel;

static struct k_mem_domain app_domain;

void start_app_thread(struct SolidSyslog* logger, k_tid_t app_thread)
{
    struct k_mem_partition* partitions[] = {
        &SolidSyslogZephyrChannelPartition,
        &app_partition,
#ifdef Z_LIBC_PARTITION_EXISTS
        &z_libc_partition,
#endif
    };
    struct SolidSyslogZephyrChannelConfig config = {
        .Logger = logger,
        .GetAppName = get_app_name,
    };

    channel = SolidSyslogZephyrChannel_Create(&config);
    k_mem_domain_init(&app_domain, ARRAY_SIZE(partitions), partitions);
    k_mem_domain_add_thread(&app_domain, app_thread);
    k_thread_start(app_thread);
}
```

Create the thread with `K_USER` and a delay of `K_FOREVER`, so it does not run
until `k_thread_start`. It then logs through the channel in place of the
logger:

```c
SolidSyslogChannel_Log(channel, &message);
```

## Running on native_sim

[native_sim](index.md#native_sim) needs nothing of the pack's own. What it
needs is Zephyr's, for the board. For the network, its offloaded sockets in
place of its TAP interface:

```text
CONFIG_NET_DRIVERS=y
CONFIG_ETH_NATIVE_TAP=n
CONFIG_NET_SOCKETS_OFFLOAD=y
CONFIG_NET_NATIVE_OFFLOADED_SOCKETS=y
```

For a store directly on a flash partition, the board's simulated flash must
allow what [a NOR flash](index.md#a-nor-flash-is-a-partition-of-the-flash-map)
is required to. Without this the first record marked sent fails to program,
and the store reports it and freezes:

```text
CONFIG_FLASH_SIMULATOR_DOUBLE_WRITES=y
```

The simulator keeps the flash in a file, `flash.bin` in the directory the
program runs from unless its `-flash` option names another, so a store and a
persistent PSA key last from one run to the next as they do on a board.

## What will catch you out

Where the build has a C library partition, a thread may read it as it starts,
and faults if its memory domain does not hold `z_libc_partition`. Zephyr
defines `Z_LIBC_PARTITION_EXISTS` in such a build, and its default domain
holds the partition.

The logger makes a user-mode thread's record on that thread's privileged
stack, so `CONFIG_PRIVILEGED_STACK_SIZE` must hold the record as well as the
call. Raise it to suit your `SOLIDSYSLOG_MAX_MESSAGE_SIZE`, or give the logger
a shared scratch.

A handshake record longer than the input buffer of Zephyr's TLS library fails
the handshake, and the failure is reported as `HANDSHAKE_REJECTED` and nothing
more. A collector's certificates can exceed the default buffer. Set
`CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN` to hold the largest record your collector
sends.

A collector with an RSA certificate signs a TLS 1.3 handshake with RSA-PSS,
which Zephyr's TLS library offers only with
`CONFIG_MBEDTLS_X509_RSASSA_PSS_SUPPORT`, and that builds only with
`CONFIG_PSA_WANT_ALG_RSA_OAEP`. Without them the collector refuses the
handshake. A certificate's validity period is checked only with
`CONFIG_MBEDTLS_HAVE_TIME_DATE`, against Zephyr's realtime clock, so set the
clock first.

Zephyr builds its TLS library without locking, which holds while one thread
makes every TLS connection. The logger's thread makes the logger's, so an
application with a thread of its own in TLS, an HTTPS server's for one, has
two, and each can interrupt the other inside the library. Where
`CONFIG_MBEDTLS_ENABLE_HEAP` gives the library its own heap, an allocation
interrupted that way corrupts it, and the device stops when the library meets
the damage.
Build the library with its locking: name a header in
`CONFIG_TF_PSA_CRYPTO_USER_CONFIG_FILE` that defines `MBEDTLS_THREADING_C` and
`MBEDTLS_THREADING_ALT`, and give `mbedtls_threading_set_alt` Zephyr's mutex
and condition variable before Zephyr sets the library up.

PSA Crypto keeps every key in use in one of `CONFIG_MBEDTLS_PSA_KEY_SLOT_COUNT`
slots, 16 by default, and a TLS session holds some for as long as it is open:
five each were measured, over TLS 1.3 with ECDSA certificates. An application
with sessions of its own can leave too few for the logger's. The logger's
session then cannot be set up, which its stream reports as
`SESSION_INIT_FAILED` with `EINVAL` as the native code, or one of the
application's fails its handshake instead. Raise the count to hold every
session the device has open at once.

Each socket takes one of the network stack's connections. A build that
resolves by DNS and holds a datagram, a TCP stream and a TLS stream can need
more than Zephyr's default `CONFIG_NET_MAX_CONN` and `CONFIG_NET_MAX_CONTEXTS`,
and a stream that cannot get one reports a connect that did not start.

`SolidSyslog_Log` takes the buffer's mutex, and a `k_mutex` may not be locked
in an interrupt handler. Log from threads. Where an interrupt has something to
say, hand it to a thread to log.

The filesystem `CONFIG_FILE_SYSTEM_LITTLEFS` builds formats the volume when a
mount fails for any reason, unless the mount carries `FS_MOUNT_FLAG_NO_FORMAT`. A media fault at start-up
can then cost the records the store was holding. Set the flag once the volume
has been formatted, and format a new one yourself with `fs_mkfs`, which
`CONFIG_FILE_SYSTEM_MKFS` builds.

A provider that has no entropy device to seed from can still build. Where
`CONFIG_MBEDTLS_PSA_CRYPTO_LEGACY_RNG` is the random source and the board has
no entropy driver, Zephyr selects `CONFIG_TEST_RANDOM_GENERATOR` and warns at
build time that it is not secure. The AES-256-GCM policy's nonces are then
predictable, and a nonce that repeats under one key breaks the encryption.
Give the board an entropy driver before you ship.

Zephyr starts that provider on the main thread's stack, before `main`. Seeding
its generator can need more than Zephyr's default `CONFIG_MAIN_STACK_SIZE`,
and an overflow there shows as a fault at boot and not as a PSA status.

## When it does not work

Have an error handler in place before anything is created. The logger from
`prj.conf` installs the one Kconfig chooses, and a build without Zephyr's
logging chooses none unless you say otherwise, as
[A logger from prj.conf](#a-logger-from-prjconf) describes. A logger you wire
yourself needs one installed before its first `Create`.
[Error severity](../../error-severity.md) says what each level is telling you.
[When it does not work](index.md#when-it-does-not-work) lists what this pack
reports and what it cannot.
