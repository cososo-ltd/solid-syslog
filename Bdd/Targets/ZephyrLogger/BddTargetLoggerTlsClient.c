/* The device's own certificate and key, registered under the client tag
 * Kconfig names, which is what makes the logger's connection mutual TLS.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerTls.h"

#include <zephyr/net/tls_credentials.h>

#include <string.h>

#include "BddBakedClientCertPem.h"
#include "BddBakedClientKeyPem.h"

static char clientCertPem[sizeof(bdd_baked_client_cert_pem) + 1U];
static char clientKeyPem[sizeof(bdd_baked_client_key_pem) + 1U];

void BddTargetLoggerTlsClient_Register(void)
{
    (void) memcpy(clientCertPem, bdd_baked_client_cert_pem, sizeof(bdd_baked_client_cert_pem));
    (void) memcpy(clientKeyPem, bdd_baked_client_key_pem, sizeof(bdd_baked_client_key_pem));
    BddTargetLoggerTls_Add(
        CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_CLIENT_TAG,
        (int) TLS_CREDENTIAL_PUBLIC_CERTIFICATE,
        clientCertPem,
        sizeof(clientCertPem)
    );
    BddTargetLoggerTls_Add(
        CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_CLIENT_TAG,
        (int) TLS_CREDENTIAL_PRIVATE_KEY,
        clientKeyPem,
        sizeof(clientKeyPem)
    );
}
