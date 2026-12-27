# Roles

A role is one capability the library needs filled, defined as a vtable in
`SolidSyslog<Role>Definition.h`. A platform adapter, a Core implementation, or
your own code fills it. Every role has a Null fallback, so an unfilled slot
degrades safely instead of dangling at link time. Core declares the roles below;
one is declared by each platform that wraps a TLS library, for itself, at the end.

Each page below is that role's contract - the vtable itself, and a generated
diagram of the backends that realise it.

## Networking

| Role | Does |
|---|---|
| [Resolver](../api/structSolidSyslogResolver.md) | turn a host and port into an address |
| [Datagram](../api/structSolidSyslogDatagram.md) | send one UDP payload |
| [Stream](../api/structSolidSyslogStream.md) | carry bytes over a connection - plain TCP, or TLS layered over it |
| [Sender](../api/structSolidSyslogSender.md) | frame a record and deliver it |

## Storage

| Role | Does |
|---|---|
| [Buffer](../api/structSolidSyslogBuffer.md) | hold records between `Log` and `Service` |
| [Store](../api/structSolidSyslogStore.md) | store and forward across an outage |
| [BlockDevice](../api/structSolidSyslogBlockDevice.md) | block-indexed storage beneath a Store |
| [File](../api/structSolidSyslogFile.md) | the file primitive beneath a BlockDevice |
| [NorFlash](../api/structSolidSyslogNorFlash.md) | a NOR flash, by erase block and offset, beneath a BlockDevice that needs no File |

A store on a NOR flash part can go through a File or through NorFlash.
[A store on NOR flash](flash-store-costs.md) measures the two on one part.

## OS primitives

| Role | Does |
|---|---|
| [Mutex](../api/structSolidSyslogMutex.md) | guard a Buffer shared across tasks |
| [AtomicCounter](../api/structSolidSyslogAtomicCounter.md) | the RFC 5424 `sequenceId` source |

## Isolated callers

| Role | Does |
|---|---|
| [Channel](../api/structSolidSyslogChannel.md) | carry an event to the logger from code isolated from it, at another privilege level or in another process |

## Evidence and integrity

| Role | Does |
|---|---|
| [StructuredData](../api/structSolidSyslogStructuredData.md) | emit one RFC 5424 SD element |
| [SecurityPolicy](../api/structSolidSyslogSecurityPolicy.md) | seal and open stored records |

## Declared per platform

The credentials vtable supplies a TLS Stream with its trust anchors, its client
credential, and any pinned peer fingerprints. Each platform that wraps a TLS
library declares its own rather than sharing one, because the material is typed
by the backend: what `Install` configures is an `SSL_CTX` under OpenSSL, an
`mbedtls_ssl_config` under Mbed TLS and a `WOLFSSL_CTX` under wolfSSL, and no
neutral vtable can carry any of them.

A backend fetches the material when a connection is being made and lets go of it
when the connection ends, so a deployment can keep credentials out of memory in
between. A file, a caller-built handle, a secure element and a keyring are all
backends of this one role.

| Contract | Platform |
|---|---|
| [OpenSSL credentials](../api/structSolidSyslogOpenSslCredentials.md) | [OpenSSL](../platforms/openssl/index.md) |
| [Mbed TLS credentials](../api/structSolidSyslogMbedTlsCredentials.md) | [Mbed TLS](../platforms/mbedtls/index.md) |
| [wolfSSL credentials](../api/structSolidSyslogWolfSslCredentials.md) | [wolfSSL](../platforms/wolfssl/index.md) |

What a TLS Stream must do with them, whichever platform provides it, is the
[TLS obligations](../tls.md) contract.

## Bring your own

Filling a role is implementing its vtable. [Porting](../porting.md) covers the
anatomy of an adapter and the invariants every one honours, and links each
contract to the backends that already realise it.

Which platform fills a role on your target is the
[capability matrix](../platforms/index.md).

<!-- markdownlint-disable MD033 - the sticky is styled HTML (.postit-note in brand.css); md_in_html keeps its body as Markdown. -->

<div class="postit-note" markdown>
**Or let us fill it.**

Nothing shipped backs the role you need? We write the platform adapter for you -
and the tests that prove it against the contract.
[Talk to us about it](https://www.cososo.co.uk/?service=solidsyslog#contact).
</div>

<!-- markdownlint-enable MD033 -->
