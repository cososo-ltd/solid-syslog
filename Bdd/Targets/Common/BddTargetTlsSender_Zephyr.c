/* The TLS sender of a Zephyr BDD target: the Zephyr pack's stream as a TLS
 * socket, with the test credentials registered with Zephyr under two tags.
 *
 * The pack takes its TLS settings at Create, and the harness changes them at
 * the prompt between connections. So the sender is given a stream of this
 * file's own, which draws a new one from the pack whenever the settings have
 * moved since the last. */
#include "BddTargetTlsSender.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <zephyr/net/tls_credentials.h>

#include "BddBakedCaBPem.h"
#include "BddBakedCaPem.h"
#include "BddBakedClientCertPem.h"
#include "BddBakedClientKeyPem.h"
#include "BddTargetMtlsConfig.h"
#include "BddTargetSwitchConfig.h"
#include "BddTargetTlsConfig.h"
#include "SolidSyslogAddress.h"
#include "SolidSyslogNullStream.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogStreamDefinition.h"
#include "SolidSyslogStreamSender.h"
#include "SolidSyslogZephyrAddress.h"
#include "SolidSyslogZephyrStream.h"
#include "SolidSyslogZephyrStreamErrors.h"

enum
{
    ANCHORS_TAG = 1,
    CLIENT_TAG = 2,
    TAG_CAPACITY = 2,
    PEER_NAME_CAPACITY = 64
};

static const uint32_t MTLS_MODE_VERSION_BIT = 0x80000000U;

/* Zephyr keeps the pointer it is given, and its PEM parser wants the
 * terminator the baked arrays do not carry. */
static char caPem[sizeof(bdd_baked_ca_pem) + 1U];
static char caBPem[sizeof(bdd_baked_ca_b_pem) + 1U];
static char clientCertPem[sizeof(bdd_baked_client_cert_pem) + 1U];
static char clientKeyPem[sizeof(bdd_baked_client_key_pem) + 1U];

static struct SolidSyslogStream* packStream;
static bool packStreamIsCurrent;
static bool packStreamIsFromThePool;
static uint32_t settingsVersionAtCreate;
static bool mtlsModeAtCreate;
static sec_tag_t tags[TAG_CAPACITY];
static char peerName[PEER_NAME_CAPACITY];

static struct SolidSyslogAddress* address;
static struct SolidSyslogSender* sender;

static bool RedrawingStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr);
static bool RedrawingStream_Send(struct SolidSyslogStream* base, const void* buffer, size_t size);
static SolidSyslogSsize RedrawingStream_Read(struct SolidSyslogStream* base, void* buffer, size_t size);
static void RedrawingStream_Close(struct SolidSyslogStream* base);
static uint32_t RedrawingStream_Version(struct SolidSyslogStream* base);
static void DrawPackStream(void);
static void ReturnPackStream(void);
static size_t RegisterCredentials(void);
static bool RegisterAnchors(void);
static bool RegisterClientCredential(void);
static void Register(sec_tag_t tag, enum tls_credential_type type, const char* pem, size_t size);
static void DispatchEndpoint(struct SolidSyslogEndpoint* endpoint, void* context);
static uint32_t DispatchEndpointVersion(void* context);

static struct SolidSyslogStream redrawingStream = {
    .Open = RedrawingStream_Open,
    .Send = RedrawingStream_Send,
    .Read = RedrawingStream_Read,
    .Close = RedrawingStream_Close,
    .Version = RedrawingStream_Version,
};

struct SolidSyslogSender* BddTargetTlsSender_Create(struct SolidSyslogResolver* resolver, bool mtls)
{
    /* The harness chooses between tls and mtls at the prompt, after this. */
    (void) mtls;

    (void) memcpy(caPem, bdd_baked_ca_pem, sizeof(bdd_baked_ca_pem));
    (void) memcpy(caBPem, bdd_baked_ca_b_pem, sizeof(bdd_baked_ca_b_pem));
    (void) memcpy(clientCertPem, bdd_baked_client_cert_pem, sizeof(bdd_baked_client_cert_pem));
    (void) memcpy(clientKeyPem, bdd_baked_client_key_pem, sizeof(bdd_baked_client_key_pem));

    packStream = SolidSyslogNullStream_Get();
    packStreamIsCurrent = false;
    packStreamIsFromThePool = false;
    address = SolidSyslogZephyrAddress_Create();

    static struct SolidSyslogStreamSenderConfig senderConfig;
    senderConfig = (struct SolidSyslogStreamSenderConfig) {0};
    senderConfig.Resolver = resolver;
    senderConfig.Stream = &redrawingStream;
    senderConfig.Address = address;
    senderConfig.Endpoint = DispatchEndpoint;
    senderConfig.EndpointVersion = DispatchEndpointVersion;
    sender = SolidSyslogStreamSender_Create(&senderConfig);
    return sender;
}

void BddTargetTlsSender_Destroy(void)
{
    SolidSyslogStreamSender_Destroy(sender);
    ReturnPackStream();
    packStreamIsCurrent = false;
    SolidSyslogZephyrAddress_Destroy(address);
}

const struct SolidSyslogErrorSource* BddTargetTlsSender_ErrorSource(void)
{
    return &SolidSyslogZephyrStreamTlsErrorSource;
}

/* The sender closes before it opens, so the pack's stream is never open
 * when it is replaced. */
static bool RedrawingStream_Open(struct SolidSyslogStream* base, const struct SolidSyslogAddress* addr)
{
    (void) base;
    bool settingsMoved = (BddTargetTlsConfig_GetStreamVersion(NULL) != settingsVersionAtCreate) ||
                         (BddTargetSwitchConfig_IsMtlsMode() != mtlsModeAtCreate);
    if (!packStreamIsCurrent || settingsMoved)
    {
        DrawPackStream();
    }
    return SolidSyslogStream_Open(packStream, addr);
}

static void DrawPackStream(void)
{
    ReturnPackStream();
    settingsVersionAtCreate = BddTargetTlsConfig_GetStreamVersion(NULL);
    mtlsModeAtCreate = BddTargetSwitchConfig_IsMtlsMode();

    /* NULL asks for no name and no opt-out, and "" is the opt-out. */
    const char* name = BddTargetTlsConfig_GetServerName();
    bool optedOut = (name != NULL) && (name[0] == '\0');
    if ((name != NULL) && !optedOut)
    {
        (void) snprintf(peerName, sizeof(peerName), "%s", name);
    }

    static struct SolidSyslogZephyrStreamTls tls;
    tls = (struct SolidSyslogZephyrStreamTls) {0};
    tls.SecurityTags = tags;
    tls.SecurityTagCount = RegisterCredentials();
    tls.PeerHostname = ((name != NULL) && !optedOut) ? peerName : NULL;
    tls.VerifyPeerName = !optedOut;
    tls.Fingerprints = BddTargetTlsConfig_GetPeerFingerprints();
    tls.FingerprintCount = BddTargetTlsConfig_GetPeerFingerprintCount();

    struct SolidSyslogZephyrStreamConfig config = {.Tls = &tls};
    packStream = SolidSyslogZephyrStream_Create(&config);
    packStreamIsCurrent = true;
    packStreamIsFromThePool = (packStream != SolidSyslogNullStream_Get());
}

/* A TLS block the pack refuses is answered with the shared Null stream, which
 * is not the pool's to take back. */
static void ReturnPackStream(void)
{
    if (packStreamIsFromThePool)
    {
        SolidSyslogZephyrStream_Destroy(packStream);
        packStreamIsFromThePool = false;
    }
    packStream = SolidSyslogNullStream_Get();
}

/* Under the same two tags each time, so what a scenario rotates in replaces
 * what was there. A tag is handed to the stream only when it holds something. */
static size_t RegisterCredentials(void)
{
    size_t count = 0U;
    if (RegisterAnchors())
    {
        tags[count] = ANCHORS_TAG;
        count++;
    }
    if (RegisterClientCredential())
    {
        tags[count] = CLIENT_TAG;
        count++;
    }
    return count;
}

static bool RegisterAnchors(void)
{
    const char* name = BddTargetTlsConfig_GetTrustAnchorName();
    bool registered = true;
    (void) tls_credential_delete(ANCHORS_TAG, TLS_CREDENTIAL_CA_CERTIFICATE);
    if (strcmp(name, "ca") == 0)
    {
        Register(ANCHORS_TAG, TLS_CREDENTIAL_CA_CERTIFICATE, caPem, sizeof(caPem));
    }
    else if (strcmp(name, "ca-b") == 0)
    {
        Register(ANCHORS_TAG, TLS_CREDENTIAL_CA_CERTIFICATE, caBPem, sizeof(caBPem));
    }
    else
    {
        /* "none" - no anchors. */
        registered = false;
    }
    return registered;
}

/* The mutual-TLS transport presents a credential by construction, and the
 * plain TLS transport presents what the knob says. */
static bool RegisterClientCredential(void)
{
    const char* name = BddTargetTlsConfig_GetClientCredentialName();
    bool presentsPair = BddTargetSwitchConfig_IsMtlsMode() || (strcmp(name, "client") == 0);
    bool presentsCertificate = presentsPair || (strcmp(name, "cert-only") == 0);
    (void) tls_credential_delete(CLIENT_TAG, TLS_CREDENTIAL_PUBLIC_CERTIFICATE);
    (void) tls_credential_delete(CLIENT_TAG, TLS_CREDENTIAL_PRIVATE_KEY);
    if (presentsCertificate)
    {
        Register(CLIENT_TAG, TLS_CREDENTIAL_PUBLIC_CERTIFICATE, clientCertPem, sizeof(clientCertPem));
    }
    if (presentsPair)
    {
        Register(CLIENT_TAG, TLS_CREDENTIAL_PRIVATE_KEY, clientKeyPem, sizeof(clientKeyPem));
    }
    return presentsCertificate;
}

static void Register(sec_tag_t tag, enum tls_credential_type type, const char* pem, size_t size)
{
    int rc = tls_credential_add(tag, type, pem, size);
    if (rc != 0)
    {
        (void) printf("[tls] credential %d under tag %d not registered: %d\n", (int) type, (int) tag, rc);
    }
}

static bool RedrawingStream_Send(struct SolidSyslogStream* base, const void* buffer, size_t size)
{
    (void) base;
    return SolidSyslogStream_Send(packStream, buffer, size);
}

static SolidSyslogSsize RedrawingStream_Read(struct SolidSyslogStream* base, void* buffer, size_t size)
{
    (void) base;
    return SolidSyslogStream_Read(packStream, buffer, size);
}

static void RedrawingStream_Close(struct SolidSyslogStream* base)
{
    (void) base;
    SolidSyslogStream_Close(packStream);
}

/* What the sender reads to decide whether to reconnect: it moves when the
 * harness changes a TLS setting, and when it changes between tls and mtls. */
static uint32_t RedrawingStream_Version(struct SolidSyslogStream* base)
{
    (void) base;
    uint32_t mode = BddTargetSwitchConfig_IsMtlsMode() ? MTLS_MODE_VERSION_BIT : 0U;
    return BddTargetTlsConfig_GetStreamVersion(NULL) ^ mode;
}

/* tls and mtls share the one sender, and differ in the port they go to. */
static void DispatchEndpoint(struct SolidSyslogEndpoint* endpoint, void* context)
{
    if (BddTargetSwitchConfig_IsMtlsMode())
    {
        BddTargetMtlsConfig_GetEndpoint(endpoint, context);
    }
    else
    {
        BddTargetTlsConfig_GetEndpoint(endpoint, context);
    }
}

static uint32_t DispatchEndpointVersion(void* context)
{
    return BddTargetSwitchConfig_IsMtlsMode() ? BddTargetMtlsConfig_GetEndpointVersion(context)
                                              : BddTargetTlsConfig_GetEndpointVersion(context);
}
