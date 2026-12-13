/* The mbedTLS BDD TLS sender, shared by every QEMU target that has one.
 *
 * Composes:
 *   - BddTargetTlsInnerStream       inner TCP transport, one file per network pack
 *   - SolidSyslogMbedTlsStream      TLS over the injected Stream
 *   - SolidSyslogStreamSender       RFC 6587 octet-counting framing
 *
 * Which network pack provides the inner stream and the address handle is the
 * only thing that differs between one such target and another, so that is all
 * BddTargetTlsInnerStream.h carries and everything below is common. The mbedTLS
 * adapter takes pre-built handles (mbedtls_ctr_drbg, mbedtls_x509_crt, mbedtls_pk_context)
 * rather than file paths, because MBEDTLS_FS_IO is disabled in the integrator
 * config - there is no host path reachable from QEMU. The demo CA / client cert /
 * client key PEMs travel as `static const` arrays in rodata, baked at CMake-time
 * by xxd -i from Bdd/syslog-ng/tls/ ca.pem / client.pem / client.key. The arrays
 * are parsed once on first BddTargetTlsSender_Create call.
 *
 * Entropy + CTR_DRBG also live in this TU rather than in main.c so all
 * mbedTLS-specific state is one file's responsibility. The entropy source
 * is deliberately weak - see DemoEntropySource - and an audit-trail
 * WARNING is emitted via printf on first init.
 */

#include "BddTargetTlsSender.h"
#include "BddTargetTlsSenderRng.h"
#include "SolidSyslogMbedTlsStreamErrors.h"

#include "BddTargetClock.h"
#include "BddTargetMtlsConfig.h"
#include "BddTargetOsPrimitives.h"
#include "BddTargetSwitchConfig.h"
#include "BddTargetTlsConfig.h"
#include "BddTargetTlsInnerStream.h"
#include "BddTargetMbedTlsCredentials.h"
#include "SolidSyslogMbedTlsStream.h"
#include "SolidSyslogNullSender.h"
#include "SolidSyslogStream.h"
#include "SolidSyslogStreamSender.h"

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/ssl_ciphersuites.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/platform.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

/* FreeRTOS.h is here for pvPortMalloc / vPortFree alone - CMSIS-RTOS2
 * defines no heap, so the mbedTLS allocator below has no portable form.
 * Everything else that touches the OS goes through BddTargetOsPrimitives. */
#include <FreeRTOS.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "BddBakedCaBPem.h"
#include "BddBakedCaPem.h"
#include "BddBakedClientCertPem.h"
#include "BddBakedClientKeyPem.h"

struct SolidSyslogResolver;

static const uint32_t MTLS_MODE_VERSION_BIT = 0x80000000U;

static struct SolidSyslogStream* underlyingStream;
static struct SolidSyslogStream* tlsStream;
static struct SolidSyslogAddress* address;
static struct SolidSyslogSender* sender;

/* Entropy + CTR_DRBG live for the lifetime of the BDD target; one-shot init
 * gated on `mbedTlsInitialised`. mbedTLS structs are zero-initialised by
 * static storage; mbedtls_*_init is still called explicitly because the
 * library treats post-init / post-free as the same state. */
static mbedtls_entropy_context entropy;
static mbedtls_ctr_drbg_context drbg;
static bool mbedTlsInitialised;

/* mbedtls_x509_crt_parse / mbedtls_pk_parse_key require NUL-terminated PEM
 * input. xxd -i doesn't append a NUL, so we hold a +1-sized copy here and
 * NUL-terminate at parse time. The cost is one extra byte per PEM in BSS;
 * cheaper than the shell pipeline that would be needed to bake the NUL at
 * CMake time. */
static unsigned char caPemBuf[sizeof(bdd_baked_ca_pem) + 1U];
static unsigned char caBPemBuf[sizeof(bdd_baked_ca_b_pem) + 1U];
static unsigned char clientCertPemBuf[sizeof(bdd_baked_client_cert_pem) + 1U];
static unsigned char clientKeyPemBuf[sizeof(bdd_baked_client_key_pem) + 1U];

static mbedtls_x509_crt caChain;
static mbedtls_x509_crt caChainB;
static mbedtls_x509_crt clientCertChain;
static mbedtls_pk_context clientKey;

/* mbedTLS allocates its per-SSL-context IN/OUT buffers (~6 KiB combined) and
 * handshake state (~10 KiB) via libc calloc - on this FreeRTOS target that
 * funnels through newlib's tiny syscall heap (~4 KiB, see Syscalls.c),
 * which can't satisfy a single TLS context. Redirect to pvPortMalloc so
 * mbedTLS allocates from the 96 KiB FreeRTOS heap_4 region instead - the
 * standard FreeRTOS+mbedTLS integration. Gated on MBEDTLS_PLATFORM_MEMORY in
 * mbedtls_user_config.h. The zero-fill mirrors libc calloc's contract. */
static void* FreeRtosMbedTlsCalloc(size_t nmemb, size_t size)
{
    void* result = NULL;
    /* Guard the multiplication against wrap BEFORE multiplying: a maliciously
     * huge request must not underestimate the allocation size, or pvPortMalloc
     * would hand back a too-small buffer the caller then writes past. With size
     * already known non-zero, nmemb <= SIZE_MAX / size proves nmemb * size fits. */
    if ((nmemb != 0U) && (size != 0U) && (nmemb <= (SIZE_MAX / size)))
    {
        size_t bytes = nmemb * size;
        result = pvPortMalloc(bytes);
        if (result != NULL)
        {
            memset(result, 0, bytes);
        }
    }
    return result;
}

static void FreeRtosMbedTlsFree(void* ptr)
{
    if (ptr != NULL)
    {
        vPortFree(ptr);
    }
}

/* PSA crypto's randomness hook (gated on MBEDTLS_PSA_CRYPTO_EXTERNAL_RNG in
 * the user config). mbedTLS 3.6's TLS 1.3 path drives PSA crypto, and PSA's
 * built-in entropy collector returns PSA_ERROR_INSUFFICIENT_ENTROPY on
 * MBEDTLS_NO_PLATFORM_ENTROPY targets - bypass it by feeding PSA from the
 * same CTR_DRBG the classic mbedTLS API already uses. The DRBG must be
 * seeded before psa_crypto_init() so the first PSA crypto operation can
 * draw bytes - EnsureMbedTlsInitialised below enforces that ordering. */
psa_status_t mbedtls_psa_external_get_random(
    mbedtls_psa_external_random_context_t* context,
    uint8_t* output,
    size_t outputSize,
    size_t* outputLength
)
{
    (void) context;
    if (mbedtls_ctr_drbg_random(&drbg, output, outputSize) != 0)
    {
        return PSA_ERROR_GENERIC_ERROR;
    }
    *outputLength = outputSize;
    return PSA_SUCCESS;
}

/* Demo-only entropy: XOR the uptime in milliseconds, a per-call counter, and
 * the destination address (which varies per call) into each output byte.
 * Quality is intentionally terrible - QEMU has no real source - and the
 * "demo-only entropy" printf emit at the end of EnsureMbedTlsInitialised
 * makes that explicit. Real integrators on bare-metal would replace this
 * with TRNG / HSM bytes. */
static int DemoEntropySource(void* data, unsigned char* output, size_t len, size_t* olen)
{
    (void) data;
    static uint32_t counter = 0U;
    for (size_t i = 0U; i < len; i++)
    {
        counter++;
        uint32_t mix =
            (uint32_t) BddTargetOsPrimitives_UptimeMilliseconds() ^ counter ^ (uint32_t) (uintptr_t) &output[i];
        output[i] = (unsigned char) ((mix >> ((i % 4U) * 8U)) & 0xFFU);
    }
    *olen = len;
    return 0;
}

/* mbedTLS asks for this by name when MBEDTLS_PLATFORM_MS_TIME_ALT is set. It
   wants a monotonic millisecond counter rather than a wall clock, which is what
   the scheduler's tick already is. */
mbedtls_ms_time_t mbedtls_ms_time(void)
{
    return (mbedtls_ms_time_t) BddTargetOsPrimitives_UptimeMilliseconds();
}

static uint32_t UptimeSeconds(void)
{
    return (uint32_t) (BddTargetOsPrimitives_UptimeMilliseconds() / 1000U);
}

/* mbedTLS calls this as mbedtls_time: the target's mbedtls_user_config.h names
   it as MBEDTLS_PLATFORM_TIME_MACRO, and declares it. The clock is seeded at
   build time and advanced by uptime, which is enough to place the device inside
   or outside a certificate's validity window. */
mbedtls_time_t BddTargetTlsSender_MbedTlsTime(mbedtls_time_t* timer)
{
    mbedtls_time_t now = (mbedtls_time_t) BddTargetClock_Now();
    if (timer != NULL)
    {
        *timer = now;
    }
    return now;
}

/* Idempotent: safe to call from BddTargetTlsSender_Create on every invocation
 * even though the first call is the only one that does real work. mbedTLS
 * state for entropy/DRBG/cert/key lives at file scope and survives across
 * connect/disconnect cycles.
 *
 * Each major step emits a printf diagnostic and yields one tick to the
 * scheduler. Under QEMU the DRBG seed + cert/key parses can each
 * take several seconds (mbedTLS does serious crypto work - RSA key
 * parse, ECDHE primes, ASN.1 walks); without the yields, lower-priority tasks
 * would starve until init finishes, and without the diagnostic prints the
 * boot would appear to hang. */
static void EnsureMbedTlsInitialised(void)
{
    if (mbedTlsInitialised)
    {
        return;
    }

    /* Boot diagnostics via printf rather than SolidSyslog_Error because main's
     * error handler installation happens AFTER BddTargetTlsSender_Create -
     * the default no-op handler would otherwise swallow these. */
    (void) printf("[mbedtls] init entropy + DRBG seed (slow under QEMU)\r\n");
    BddTargetOsPrimitives_Sleep(1);

    /* Redirect mbedTLS allocations to the FreeRTOS heap before any
     * mbedtls_*_init runs. Must come first - once an ssl_setup runs against
     * the default libc calloc and fails, the failure mode is heap exhaustion
     * inside newlib's 4 KiB syscall heap, not a recoverable error. */
    mbedtls_platform_set_calloc_free(FreeRtosMbedTlsCalloc, FreeRtosMbedTlsFree);

    /* Start the wall clock mbedTLS reads through BddTargetTlsSender_MbedTlsTime,
       so certificate validity is checked here as it is on a hosted target.
       Until this runs the clock stands at the instant the image was built. */
    BddTargetClock_Initialise(UptimeSeconds);

    mbedtls_entropy_init(&entropy);
    /* Registered as MBEDTLS_ENTROPY_SOURCE_STRONG even though the demo
     * randomness is intentionally terrible. The STRONG/WEAK label is
     * checked structurally by `mbedtls_entropy_func`, which requires at
     * least MBEDTLS_ENTROPY_BLOCK_SIZE bytes of strong contribution per
     * call - without any strong source registered, every
     * `mbedtls_ctr_drbg_seed` returns ENTROPY_SOURCE_FAILED (-0x0034)
     * after looping 256 times trying to satisfy the threshold. The
     * "demo-only entropy" notice printed at the end of this function is
     * the real quality assertion; real integrators replace this with a
     * TRNG / HSM source. */
    mbedtls_entropy_add_source(
        &entropy,
        DemoEntropySource,
        NULL,
        MBEDTLS_ENTROPY_BLOCK_SIZE,
        MBEDTLS_ENTROPY_SOURCE_STRONG
    );

    mbedtls_ctr_drbg_init(&drbg);
    static const unsigned char personalization[] = "solidsyslog-freertos-bdd";
    int drbgSeedRc =
        mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, personalization, sizeof(personalization) - 1U);
    if (drbgSeedRc != 0)
    {
        (void
        ) printf("[mbedtls] ctr_drbg_seed FAILED rc=-0x%04x; TLS slot will be unusable\r\n", (unsigned) -drbgSeedRc);
        return;
    }
    BddTargetOsPrimitives_Sleep(1);

    /* mbedTLS 3.6 routes TLS 1.3 cryptography through PSA, so psa_crypto_init()
     * must succeed before the first handshake or mbedtls_ssl_handshake returns
     * MBEDTLS_ERR_ERROR_GENERIC_ERROR (-0x0001) at the first state transition.
     * MBEDTLS_PSA_CRYPTO_EXTERNAL_RNG in the user config disables PSA's
     * built-in entropy collector (which would otherwise return
     * PSA_ERROR_INSUFFICIENT_ENTROPY on this no-platform-entropy target), so
     * the init only succeeds once the DRBG is seeded above - that's why this
     * sits after the seed step. Idempotent across subsequent calls. */
    psa_status_t psaRc = psa_crypto_init();
    if (psaRc != PSA_SUCCESS)
    {
        (void) printf("[mbedtls] psa_crypto_init FAILED rc=%d; TLS slot will be unusable\r\n", (int) psaRc);
        return;
    }

    (void) printf("[mbedtls] parsing CA chain\r\n");

    memcpy(caPemBuf, bdd_baked_ca_pem, sizeof(bdd_baked_ca_pem));
    caPemBuf[sizeof(bdd_baked_ca_pem)] = '\0';
    mbedtls_x509_crt_init(&caChain);
    int caParseRc = mbedtls_x509_crt_parse(&caChain, caPemBuf, sizeof(caPemBuf));
    if (caParseRc != 0)
    {
        (void
        ) printf("[mbedtls] CA chain parse FAILED rc=-0x%04x; TLS slot will be unusable\r\n", (unsigned) -caParseRc);
        return;
    }
    BddTargetOsPrimitives_Sleep(1);

    memcpy(caBPemBuf, bdd_baked_ca_b_pem, sizeof(bdd_baked_ca_b_pem));
    caBPemBuf[sizeof(bdd_baked_ca_b_pem)] = '\0';
    mbedtls_x509_crt_init(&caChainB);
    int caBParseRc = mbedtls_x509_crt_parse(&caChainB, caBPemBuf, sizeof(caBPemBuf));
    if (caBParseRc != 0)
    {
        (void) printf(
            "[mbedtls] second CA parse FAILED rc=-0x%04x; cells selecting it will be unusable\r\n",
            (unsigned) -caBParseRc
        );
        return;
    }
    BddTargetOsPrimitives_Sleep(1);

    (void) printf("[mbedtls] parsing client cert chain\r\n");

    memcpy(clientCertPemBuf, bdd_baked_client_cert_pem, sizeof(bdd_baked_client_cert_pem));
    clientCertPemBuf[sizeof(bdd_baked_client_cert_pem)] = '\0';
    mbedtls_x509_crt_init(&clientCertChain);
    int clientCertParseRc = mbedtls_x509_crt_parse(&clientCertChain, clientCertPemBuf, sizeof(clientCertPemBuf));
    if (clientCertParseRc != 0)
    {
        (void) printf(
            "[mbedtls] client cert parse FAILED rc=-0x%04x; mTLS will be unusable\r\n",
            (unsigned) -clientCertParseRc
        );
        return;
    }
    BddTargetOsPrimitives_Sleep(1);

    (void) printf("[mbedtls] parsing client key (RSA — slowest step)\r\n");

    memcpy(clientKeyPemBuf, bdd_baked_client_key_pem, sizeof(bdd_baked_client_key_pem));
    clientKeyPemBuf[sizeof(bdd_baked_client_key_pem)] = '\0';
    mbedtls_pk_init(&clientKey);
    int clientKeyParseRc = mbedtls_pk_parse_key(
        &clientKey,
        clientKeyPemBuf,
        sizeof(clientKeyPemBuf),
        NULL,
        0U,
        mbedtls_ctr_drbg_random,
        &drbg
    );
    if (clientKeyParseRc != 0)
    {
        (void) printf(
            "[mbedtls] client key parse FAILED rc=-0x%04x; mTLS will be unusable\r\n",
            (unsigned) -clientKeyParseRc
        );
        return;
    }
    BddTargetOsPrimitives_Sleep(1);

    /* Audit trail: every cold boot of this target announces the demo-only
     * entropy explicitly. Integrators porting this off the BDD target should
     * see this and replace DemoEntropySource with TRNG before shipping. The
     * `mbedTlsInitialised = true` latch happens only after every fail-able
     * step above has succeeded - partial-init state would silently degrade
     * later handshakes into confusing "internal" errors. */
    (void) printf("[mbedtls] init complete. WARNING: demo-only entropy "
                  "(uptime + per-call counter). Not for production.\r\n");

    mbedTlsInitialised = true;
}

/* Dispatch the StreamSender's endpoint+version callbacks based on whether
 * the harness most recently selected `tls` or `mtls` over the UART. tls
 * and mtls share BDD_TARGET_SWITCH_TLS (and therefore one TLS stream / one
 * TCP socket / one mbedTLS context); only the destination port (6514 vs
 * 6515) differs at Connect time. The mTLS port's syslog-ng listener
 * peer-verifies the client cert that the wrapper wires unconditionally
 * below, and the plain-TLS port's listener accepts it as optional-untrusted
 * - so the same client identity works on both ports. */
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

/* What the sender reads from the stream to decide whether to reconnect: it
 * moves when the harness changes a TLS setting, and when it changes between
 * tls and mtls. The endpoint version above cannot stand in for it - the
 * mutual-TLS endpoint's version never moves. */
static uint32_t StreamVersion(void* context)
{
    uint32_t mode = BddTargetSwitchConfig_IsMtlsMode() ? MTLS_MODE_VERSION_BIT : 0U;
    return BddTargetTlsConfig_GetStreamVersion(context) ^ mode;
}

/* Plain-TLS and mTLS share one SNI on this oracle (CN/SAN = "syslog-ng"), so
 * BddTargetTlsConfig_GetServerName and BddTargetMtlsConfig_GetServerName return
 * the same string. Use the TLS one to make the equivalence explicit. */
static void BddTargetTlsSender_ApplyCipherPolicy(struct SolidSyslogMbedTlsProfile* profile);

static void BddTargetTlsSender_Profile(struct SolidSyslogMbedTlsProfile* profile, void* context)
{
    (void) context;
    profile->ServerName = BddTargetTlsConfig_GetServerName();
    BddTargetTlsSender_ApplyCipherPolicy(profile);
}

/* One intent token, one backend-typed list. Mbed TLS covers both TLS versions
   with a single array, so each token names its suite at either version - a
   policy that bound only the TLS 1.2 half would leave a 1.3 connection free to
   negotiate whatever both ends prefer. The arrays are static so they outlive
   this call; Mbed TLS does not copy them. */
static void BddTargetTlsSender_ApplyCipherPolicy(struct SolidSyslogMbedTlsProfile* profile)
{
    static const int OFFERED[] = {MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256, MBEDTLS_TLS1_3_AES_128_GCM_SHA256, 0};
    static const int UNOFFERED[] = {MBEDTLS_TLS_DHE_RSA_WITH_AES_128_CCM_8, MBEDTLS_TLS1_3_AES_128_CCM_8_SHA256, 0};

    const char* policy = BddTargetTlsConfig_GetCipherPolicyName();
    if (strcmp(policy, "offered") == 0)
    {
        profile->CipherSuites = OFFERED;
    }
    else if (strcmp(policy, "unoffered") == 0)
    {
        profile->CipherSuites = UNOFFERED;
    }
    else
    {
        /* "default" - whatever the build enables, which is what an integrator
           who supplies no policy gets. */
    }
}

struct SolidSyslogSender* BddTargetTlsSender_Create(struct SolidSyslogResolver* resolver, bool mtls)
{
    /* `mtls` is honoured for cross-platform contract uniformity but does not
     * gate cert wiring on FreeRTOS - both TLS and mTLS BDD scenarios share
     * one Switching slot here, and `set transport mtls` arrives over the UART
     * AFTER this Create call has run. Wiring the client identity
     * unconditionally lets the dispatcher above flip ports at runtime without
     * needing a sender re-create. */
    (void) mtls;

    EnsureMbedTlsInitialised();
    if (!mbedTlsInitialised)
    {
        /* EnsureMbedTlsInitialised already printed a [mbedtls] ... FAILED
         * diagnostic explaining which step tripped. Returning the shared
         * NullSender here keeps the bad-setup contract intact - the
         * SwitchingSender's tls slot drops messages cleanly rather than
         * failing opaquely later inside MbedTlsStream_Open, and the
         * statics below stay NULL so BddTargetTlsSender_Destroy can
         * detect the short-circuit. */
        return SolidSyslogNullSender_Get();
    }
    /* Inner byte transport: whichever network pack this target links. */
    underlyingStream = BddTargetTlsInnerStream_CreateStream();

    static struct SolidSyslogMbedTlsStreamConfig tlsStreamConfig;
    tlsStreamConfig = (struct SolidSyslogMbedTlsStreamConfig) {0};
    tlsStreamConfig.Transport = underlyingStream;
    tlsStreamConfig.Sleep = BddTargetOsPrimitives_Sleep;
    tlsStreamConfig.Rng = &drbg;
    tlsStreamConfig.Version = StreamVersion;
    tlsStreamConfig.Profile = BddTargetTlsSender_Profile;
    BddTargetMbedTlsCredentials_Wire(&caChain, &caChainB, &clientCertChain, &clientKey);
    tlsStreamConfig.Credentials = BddTargetMbedTlsCredentials_Get();
    tlsStream = SolidSyslogMbedTlsStream_Create(&tlsStreamConfig);

    address = BddTargetTlsInnerStream_CreateAddress();

    static struct SolidSyslogStreamSenderConfig senderConfig;
    senderConfig = (struct SolidSyslogStreamSenderConfig) {0};
    senderConfig.Resolver = resolver;
    senderConfig.Stream = tlsStream;
    senderConfig.Address = address;
    senderConfig.Endpoint = DispatchEndpoint;
    senderConfig.EndpointVersion = DispatchEndpointVersion;
    sender = SolidSyslogStreamSender_Create(&senderConfig);

    return sender;
}

void BddTargetTlsSender_Destroy(void)
{
    /* If EnsureMbedTlsInitialised failed, Create short-circuited to the
     * shared NullSender and never assigned the file-scope statics - there
     * is nothing to release. The pool-backed Destroy helpers tolerate
     * a NULL handle but skipping makes the no-op explicit. */
    if (sender == NULL)
    {
        return;
    }
    SolidSyslogStreamSender_Destroy(sender);
    BddTargetTlsInnerStream_DestroyAddress(address);
    SolidSyslogMbedTlsStream_Destroy(tlsStream);
    BddTargetTlsInnerStream_DestroyStream(underlyingStream);

    /* Entropy / DRBG / parsed certs survive across Destroy -> Create cycles to
     * avoid re-seeding on every reconnect. Real teardown only happens at
     * process exit, which the FreeRTOS target never reaches. */
}

struct mbedtls_ctr_drbg_context* BddTargetTlsSender_GetRng(void)
{
    return &drbg;
}

const struct SolidSyslogErrorSource* BddTargetTlsSender_ErrorSource(void)
{
    return &SolidSyslogMbedTlsStreamErrorSource;
}
