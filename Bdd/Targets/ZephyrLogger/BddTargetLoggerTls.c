/* The trust anchors of the logger's TLS sender, registered under the tag
 * Kconfig names.
 * Target build only, so not host-tested: the BDD run covers it. */
#include "BddTargetLoggerTls.h"

#include <zephyr/net/tls_credentials.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "BddBakedCaPem.h"
#include "BddTargetLoggerCollector.h"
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

/* The listener and the name its certificate must be for are the collector's,
 * which the application answers the logger with. The harness's `none` and
 * its empty name ask for no check, which is Kconfig's to turn off and not
 * the application's, so neither is taken. */
bool BddTargetLoggerTls_SetByName(const char* name, const char* value)
{
    bool applied = false;
    if (strcmp(name, "tls-port") == 0)
    {
        unsigned long port = 0U;
        applied = BddTargetMessageSettings_TryParseNumber(value, &port) && (port > 0U) && (port <= UINT16_MAX);
        if (applied)
        {
            BddTargetLoggerCollector_SetTlsPort((uint16_t) port);
        }
    }
    else if (strcmp(name, "tls-name") == 0)
    {
        applied = (value[0] != '\0') && (strcmp(value, "none") != 0) && BddTargetLoggerCollector_SetTlsPeerName(value);
    }
    else
    {
        /* Not a setting this image can honour. */
    }
    return applied;
}
