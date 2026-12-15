/* The trust anchors of the logger's TLS sender, registered under the tag
 * Kconfig names.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerTls.h"

#include <zephyr/net/tls_credentials.h>

#include <stdio.h>
#include <string.h>

#include "BddBakedCaPem.h"
#include "BddTargetMessageSettings.h"

/* Zephyr keeps the pointer it is given, and its PEM parser wants the
 * terminator the baked array does not carry. */
static char caPem[sizeof(bdd_baked_ca_pem) + 1U];

void BddTargetLoggerTls_Register(void)
{
    (void) memcpy(caPem, bdd_baked_ca_pem, sizeof(bdd_baked_ca_pem));
    BddTargetLoggerTls_Add(
        CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_TRUST_TAG,
        (int) TLS_CREDENTIAL_CA_CERTIFICATE,
        caPem,
        sizeof(caPem)
    );
    BddTargetLoggerTlsClient_Register();
}

void BddTargetLoggerTls_Add(int tag, int type, const char* pem, unsigned long size)
{
    int rc = tls_credential_add((sec_tag_t) tag, (enum tls_credential_type) type, pem, size);
    if (rc != 0)
    {
        (void) printf("[tls] credential %d under tag %d not registered: %d\n", type, tag, rc);
    }
}

/* Kconfig fixed the port when the image was built, so the harness may name
 * that one and no other. */
bool BddTargetLoggerTls_SetByName(const char* name, const char* value)
{
    bool applied = false;
    if (strcmp(name, "tls-port") == 0)
    {
        unsigned long port = 0U;
        applied = BddTargetMessageSettings_TryParseNumber(value, &port) &&
                  (port == (unsigned long) CONFIG_SOLIDSYSLOG_ZEPHYR_LOGGER_TLS_PORT);
    }
    return applied;
}
